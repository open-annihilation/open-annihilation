// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window, grid, page, scroll button, stage button, and edit box construction,
// checked against the recorded calls and changed bytes.

#include "oa/kingdoms/ui/gui/button_edit.hpp"
#include "oa/kingdoms/ui/gui/grid_page.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <istream>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <vector>

// Reference cases, generated: set gpgsmyytkn, 4 cases. Do not edit by hand.
enum WindowCreateBuffer : int8_t { window_create_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowCreateCase {
    const char* name{};
    uint32_t ecx{};
    WindowCreateRef result{};
    /// Index into window_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowCreateCase window_create_cases[] = {
    {"clear register", 0u, {window_create_storage, 0}, 0, 56, 0, 2},
    {"marked register", 287454020u, {window_create_storage, 0}, 56, 56, 2, 2},
    {"low byte only", 90u, {window_create_storage, 0}, 112, 56, 4, 2},
    {"no storage", 287454020u, {-1, 0}, 168, 0, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindowCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindowCreateChange window_create_changes[] = {
    {window_create_storage, 0, 0x10},   {window_create_storage, 1, 0x99},
    {window_create_storage, 2, 0xb0},   {window_create_storage, 3, 0x00},
    {window_create_storage, 44, 0x00},  {window_create_storage, 48, 0x00},
    {window_create_storage, 49, 0x00},  {window_create_storage, 50, 0x00},
    {window_create_storage, 51, 0x00},  {window_create_storage, 52, 0x00},
    {window_create_storage, 53, 0x00},  {window_create_storage, 54, 0x00},
    {window_create_storage, 55, 0x00},  {window_create_storage, 56, 0x00},
    {window_create_storage, 57, 0x00},  {window_create_storage, 58, 0x00},
    {window_create_storage, 59, 0x00},  {window_create_storage, 68, 0x00},
    {window_create_storage, 72, 0x00},  {window_create_storage, 73, 0x00},
    {window_create_storage, 74, 0x00},  {window_create_storage, 75, 0x00},
    {window_create_storage, 76, 0x00},  {window_create_storage, 77, 0x00},
    {window_create_storage, 78, 0x00},  {window_create_storage, 79, 0x00},
    {window_create_storage, 80, 0x00},  {window_create_storage, 81, 0x00},
    {window_create_storage, 82, 0x00},  {window_create_storage, 83, 0x00},
    {window_create_storage, 84, 0x00},  {window_create_storage, 88, 0x00},
    {window_create_storage, 89, 0x00},  {window_create_storage, 90, 0x00},
    {window_create_storage, 91, 0x00},  {window_create_storage, 92, 0x00},
    {window_create_storage, 93, 0x00},  {window_create_storage, 94, 0x00},
    {window_create_storage, 95, 0x00},  {window_create_storage, 96, 0x00},
    {window_create_storage, 97, 0x00},  {window_create_storage, 98, 0x00},
    {window_create_storage, 99, 0x00},  {window_create_storage, 100, 0x00},
    {window_create_storage, 104, 0x00}, {window_create_storage, 105, 0x00},
    {window_create_storage, 106, 0x00}, {window_create_storage, 107, 0x00},
    {window_create_storage, 108, 0x00}, {window_create_storage, 109, 0x00},
    {window_create_storage, 110, 0x00}, {window_create_storage, 111, 0x00},
    {window_create_storage, 112, 0x00}, {window_create_storage, 113, 0x00},
    {window_create_storage, 114, 0x00}, {window_create_storage, 115, 0x00},
    {window_create_storage, 0, 0x10},   {window_create_storage, 1, 0x99},
    {window_create_storage, 2, 0xb0},   {window_create_storage, 3, 0x00},
    {window_create_storage, 44, 0x11},  {window_create_storage, 48, 0x00},
    {window_create_storage, 49, 0x00},  {window_create_storage, 50, 0x00},
    {window_create_storage, 51, 0x00},  {window_create_storage, 52, 0x00},
    {window_create_storage, 53, 0x00},  {window_create_storage, 54, 0x00},
    {window_create_storage, 55, 0x00},  {window_create_storage, 56, 0x00},
    {window_create_storage, 57, 0x00},  {window_create_storage, 58, 0x00},
    {window_create_storage, 59, 0x00},  {window_create_storage, 68, 0x11},
    {window_create_storage, 72, 0x00},  {window_create_storage, 73, 0x00},
    {window_create_storage, 74, 0x00},  {window_create_storage, 75, 0x00},
    {window_create_storage, 76, 0x00},  {window_create_storage, 77, 0x00},
    {window_create_storage, 78, 0x00},  {window_create_storage, 79, 0x00},
    {window_create_storage, 80, 0x00},  {window_create_storage, 81, 0x00},
    {window_create_storage, 82, 0x00},  {window_create_storage, 83, 0x00},
    {window_create_storage, 84, 0x11},  {window_create_storage, 88, 0x00},
    {window_create_storage, 89, 0x00},  {window_create_storage, 90, 0x00},
    {window_create_storage, 91, 0x00},  {window_create_storage, 92, 0x00},
    {window_create_storage, 93, 0x00},  {window_create_storage, 94, 0x00},
    {window_create_storage, 95, 0x00},  {window_create_storage, 96, 0x00},
    {window_create_storage, 97, 0x00},  {window_create_storage, 98, 0x00},
    {window_create_storage, 99, 0x00},  {window_create_storage, 100, 0x11},
    {window_create_storage, 104, 0x00}, {window_create_storage, 105, 0x00},
    {window_create_storage, 106, 0x00}, {window_create_storage, 107, 0x00},
    {window_create_storage, 108, 0x00}, {window_create_storage, 109, 0x00},
    {window_create_storage, 110, 0x00}, {window_create_storage, 111, 0x00},
    {window_create_storage, 112, 0x00}, {window_create_storage, 113, 0x00},
    {window_create_storage, 114, 0x00}, {window_create_storage, 115, 0x00},
    {window_create_storage, 0, 0x10},   {window_create_storage, 1, 0x99},
    {window_create_storage, 2, 0xb0},   {window_create_storage, 3, 0x00},
    {window_create_storage, 44, 0x00},  {window_create_storage, 48, 0x00},
    {window_create_storage, 49, 0x00},  {window_create_storage, 50, 0x00},
    {window_create_storage, 51, 0x00},  {window_create_storage, 52, 0x00},
    {window_create_storage, 53, 0x00},  {window_create_storage, 54, 0x00},
    {window_create_storage, 55, 0x00},  {window_create_storage, 56, 0x00},
    {window_create_storage, 57, 0x00},  {window_create_storage, 58, 0x00},
    {window_create_storage, 59, 0x00},  {window_create_storage, 68, 0x00},
    {window_create_storage, 72, 0x00},  {window_create_storage, 73, 0x00},
    {window_create_storage, 74, 0x00},  {window_create_storage, 75, 0x00},
    {window_create_storage, 76, 0x00},  {window_create_storage, 77, 0x00},
    {window_create_storage, 78, 0x00},  {window_create_storage, 79, 0x00},
    {window_create_storage, 80, 0x00},  {window_create_storage, 81, 0x00},
    {window_create_storage, 82, 0x00},  {window_create_storage, 83, 0x00},
    {window_create_storage, 84, 0x00},  {window_create_storage, 88, 0x00},
    {window_create_storage, 89, 0x00},  {window_create_storage, 90, 0x00},
    {window_create_storage, 91, 0x00},  {window_create_storage, 92, 0x00},
    {window_create_storage, 93, 0x00},  {window_create_storage, 94, 0x00},
    {window_create_storage, 95, 0x00},  {window_create_storage, 96, 0x00},
    {window_create_storage, 97, 0x00},  {window_create_storage, 98, 0x00},
    {window_create_storage, 99, 0x00},  {window_create_storage, 100, 0x00},
    {window_create_storage, 104, 0x00}, {window_create_storage, 105, 0x00},
    {window_create_storage, 106, 0x00}, {window_create_storage, 107, 0x00},
    {window_create_storage, 108, 0x00}, {window_create_storage, 109, 0x00},
    {window_create_storage, 110, 0x00}, {window_create_storage, 111, 0x00},
    {window_create_storage, 112, 0x00}, {window_create_storage, 113, 0x00},
    {window_create_storage, 114, 0x00}, {window_create_storage, 115, 0x00},
};

enum WindowCreateCalled : uint8_t { window_create_calls_allocate, window_create_calls_base };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowCreateCall {
    WindowCreateCalled called{};
    uint8_t argument_count{};
    WindowCreateRef arguments[1]{};
    WindowCreateRef result{};
};

inline constexpr WindowCreateCall window_create_calls[] = {
    {window_create_calls_allocate, 1, {{-1, 121}}, {window_create_storage, 0}},
    {window_create_calls_base, 1, {{window_create_storage, 0}}, {-1, 0}},
    {window_create_calls_allocate, 1, {{-1, 121}}, {window_create_storage, 0}},
    {window_create_calls_base, 1, {{window_create_storage, 0}}, {-1, 0}},
    {window_create_calls_allocate, 1, {{-1, 121}}, {window_create_storage, 0}},
    {window_create_calls_base, 1, {{window_create_storage, 0}}, {-1, 0}},
    {window_create_calls_allocate, 1, {{-1, 121}}, {-1, 0}},
};
// End of reference cases gpgsmyytkn.

// Reference cases, generated: set jtxmpgnnjx, 3 cases. Do not edit by hand.
enum SingleCreateBuffer : int8_t { single_create_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SingleCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SingleCreateCase {
    const char* name{};
    uint32_t ecx{};
    SingleCreateRef result{};
    /// Index into single_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into single_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SingleCreateCase single_create_cases[] = {
    {"clear register", 0u, {single_create_storage, 0}, 0, 17, 0, 2},
    {"marked register", 287454020u, {single_create_storage, 0}, 17, 17, 2, 2},
    {"no storage", 287454020u, {-1, 0}, 34, 0, 4, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SingleCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SingleCreateChange single_create_changes[] = {
    {single_create_storage, 0, 0x10},   {single_create_storage, 1, 0x40},
    {single_create_storage, 2, 0xcd},   {single_create_storage, 3, 0x00},
    {single_create_storage, 121, 0x00}, {single_create_storage, 125, 0x00},
    {single_create_storage, 126, 0x00}, {single_create_storage, 127, 0x00},
    {single_create_storage, 128, 0x00}, {single_create_storage, 129, 0x00},
    {single_create_storage, 130, 0x00}, {single_create_storage, 131, 0x00},
    {single_create_storage, 132, 0x00}, {single_create_storage, 133, 0x00},
    {single_create_storage, 134, 0x00}, {single_create_storage, 135, 0x00},
    {single_create_storage, 136, 0x00}, {single_create_storage, 0, 0x10},
    {single_create_storage, 1, 0x40},   {single_create_storage, 2, 0xcd},
    {single_create_storage, 3, 0x00},   {single_create_storage, 121, 0x11},
    {single_create_storage, 125, 0x00}, {single_create_storage, 126, 0x00},
    {single_create_storage, 127, 0x00}, {single_create_storage, 128, 0x00},
    {single_create_storage, 129, 0x00}, {single_create_storage, 130, 0x00},
    {single_create_storage, 131, 0x00}, {single_create_storage, 132, 0x00},
    {single_create_storage, 133, 0x00}, {single_create_storage, 134, 0x00},
    {single_create_storage, 135, 0x00}, {single_create_storage, 136, 0x00},
};

enum SingleCreateCalled : uint8_t { single_create_calls_allocate, single_create_calls_gadget };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SingleCreateCall {
    SingleCreateCalled called{};
    uint8_t argument_count{};
    SingleCreateRef arguments[1]{};
    SingleCreateRef result{};
};

inline constexpr SingleCreateCall single_create_calls[] = {
    {single_create_calls_allocate, 1, {{-1, 198}}, {single_create_storage, 0}},
    {single_create_calls_gadget, 1, {{single_create_storage, 0}}, {-1, 0}},
    {single_create_calls_allocate, 1, {{-1, 198}}, {single_create_storage, 0}},
    {single_create_calls_gadget, 1, {{single_create_storage, 0}}, {-1, 0}},
    {single_create_calls_allocate, 1, {{-1, 198}}, {-1, 0}},
};
// End of reference cases jtxmpgnnjx.

// Reference cases, generated: set qgrmzwkvsh, 3 cases. Do not edit by hand.
enum GridCreateBuffer : int8_t { grid_create_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GridCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GridCreateCase {
    const char* name{};
    uint32_t ecx{};
    GridCreateRef result{};
    /// Index into grid_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grid_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GridCreateCase grid_create_cases[] = {
    {"clear register", 0u, {grid_create_storage, 0}, 0, 17, 0, 2},
    {"marked register", 287454020u, {grid_create_storage, 0}, 17, 17, 2, 2},
    {"no storage", 1u, {-1, 0}, 34, 0, 4, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GridCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GridCreateChange grid_create_changes[] = {
    {grid_create_storage, 0, 0x10},   {grid_create_storage, 1, 0x6f},
    {grid_create_storage, 2, 0xbd},   {grid_create_storage, 3, 0x00},
    {grid_create_storage, 129, 0x00}, {grid_create_storage, 133, 0x00},
    {grid_create_storage, 134, 0x00}, {grid_create_storage, 135, 0x00},
    {grid_create_storage, 136, 0x00}, {grid_create_storage, 137, 0x00},
    {grid_create_storage, 138, 0x00}, {grid_create_storage, 139, 0x00},
    {grid_create_storage, 140, 0x00}, {grid_create_storage, 141, 0x00},
    {grid_create_storage, 142, 0x00}, {grid_create_storage, 143, 0x00},
    {grid_create_storage, 144, 0x00}, {grid_create_storage, 0, 0x10},
    {grid_create_storage, 1, 0x6f},   {grid_create_storage, 2, 0xbd},
    {grid_create_storage, 3, 0x00},   {grid_create_storage, 129, 0x11},
    {grid_create_storage, 133, 0x00}, {grid_create_storage, 134, 0x00},
    {grid_create_storage, 135, 0x00}, {grid_create_storage, 136, 0x00},
    {grid_create_storage, 137, 0x00}, {grid_create_storage, 138, 0x00},
    {grid_create_storage, 139, 0x00}, {grid_create_storage, 140, 0x00},
    {grid_create_storage, 141, 0x00}, {grid_create_storage, 142, 0x00},
    {grid_create_storage, 143, 0x00}, {grid_create_storage, 144, 0x00},
};

enum GridCreateCalled : uint8_t { grid_create_calls_allocate, grid_create_calls_gadget };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GridCreateCall {
    GridCreateCalled called{};
    uint8_t argument_count{};
    GridCreateRef arguments[1]{};
    GridCreateRef result{};
};

inline constexpr GridCreateCall grid_create_calls[] = {
    {grid_create_calls_allocate, 1, {{-1, 173}}, {grid_create_storage, 0}},
    {grid_create_calls_gadget, 1, {{grid_create_storage, 0}}, {-1, 0}},
    {grid_create_calls_allocate, 1, {{-1, 173}}, {grid_create_storage, 0}},
    {grid_create_calls_gadget, 1, {{grid_create_storage, 0}}, {-1, 0}},
    {grid_create_calls_allocate, 1, {{-1, 173}}, {-1, 0}},
};
// End of reference cases qgrmzwkvsh.

// Reference cases, generated: set gvytzmwgrv, 3 cases. Do not edit by hand.
enum PageCreateBuffer : int8_t { page_create_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PageCreateCase {
    const char* name{};
    uint32_t ecx{};
    PageCreateRef result{};
    /// Index into page_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PageCreateCase page_create_cases[] = {
    {"clear register", 0u, {page_create_storage, 0}, 0, 17, 0, 2},
    {"marked register", 287454020u, {page_create_storage, 0}, 17, 17, 2, 2},
    {"no storage", 255u, {-1, 0}, 34, 0, 4, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PageCreateChange page_create_changes[] = {
    {page_create_storage, 0, 0x10},   {page_create_storage, 1, 0x48},
    {page_create_storage, 2, 0xae},   {page_create_storage, 3, 0x00},
    {page_create_storage, 125, 0x00}, {page_create_storage, 129, 0x00},
    {page_create_storage, 130, 0x00}, {page_create_storage, 131, 0x00},
    {page_create_storage, 132, 0x00}, {page_create_storage, 133, 0x00},
    {page_create_storage, 134, 0x00}, {page_create_storage, 135, 0x00},
    {page_create_storage, 136, 0x00}, {page_create_storage, 137, 0x00},
    {page_create_storage, 138, 0x00}, {page_create_storage, 139, 0x00},
    {page_create_storage, 140, 0x00}, {page_create_storage, 0, 0x10},
    {page_create_storage, 1, 0x48},   {page_create_storage, 2, 0xae},
    {page_create_storage, 3, 0x00},   {page_create_storage, 125, 0x11},
    {page_create_storage, 129, 0x00}, {page_create_storage, 130, 0x00},
    {page_create_storage, 131, 0x00}, {page_create_storage, 132, 0x00},
    {page_create_storage, 133, 0x00}, {page_create_storage, 134, 0x00},
    {page_create_storage, 135, 0x00}, {page_create_storage, 136, 0x00},
    {page_create_storage, 137, 0x00}, {page_create_storage, 138, 0x00},
    {page_create_storage, 139, 0x00}, {page_create_storage, 140, 0x00},
};

enum PageCreateCalled : uint8_t { page_create_calls_allocate, page_create_calls_panel };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageCreateCall {
    PageCreateCalled called{};
    uint8_t argument_count{};
    PageCreateRef arguments[1]{};
    PageCreateRef result{};
};

inline constexpr PageCreateCall page_create_calls[] = {
    {page_create_calls_allocate, 1, {{-1, 141}}, {page_create_storage, 0}},
    {page_create_calls_panel, 1, {{page_create_storage, 0}}, {-1, 0}},
    {page_create_calls_allocate, 1, {{-1, 141}}, {page_create_storage, 0}},
    {page_create_calls_panel, 1, {{page_create_storage, 0}}, {-1, 0}},
    {page_create_calls_allocate, 1, {{-1, 141}}, {-1, 0}},
};
// End of reference cases gvytzmwgrv.

// Reference cases, generated: set hjphzwggtt, 1 case. Do not edit by hand.
enum SbuttonConstructBuffer : int8_t { sbutton_construct_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SbuttonConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SbuttonConstructCase {
    const char* name{};
    SbuttonConstructRef self{};
    SbuttonConstructRef result{};
    /// Index into sbutton_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sbutton_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SbuttonConstructCase sbutton_construct_cases[] = {
    {"filled", {sbutton_construct_storage, 0}, {sbutton_construct_storage, 0}, 0, 4, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SbuttonConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SbuttonConstructChange sbutton_construct_changes[] = {
    {sbutton_construct_storage, 0, 0x10},
    {sbutton_construct_storage, 1, 0xf8},
    {sbutton_construct_storage, 2, 0xd5},
    {sbutton_construct_storage, 3, 0x00},
};

enum SbuttonConstructCalled : uint8_t { sbutton_construct_calls_focus_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SbuttonConstructCall {
    SbuttonConstructCalled called{};
    uint8_t argument_count{};
    SbuttonConstructRef arguments[1]{};
    SbuttonConstructRef result{};
};

inline constexpr SbuttonConstructCall sbutton_construct_calls[] = {
    {sbutton_construct_calls_focus_free, 1, {{sbutton_construct_storage, 0}}, {-1, 0}},
};
// End of reference cases hjphzwggtt.

// Reference cases, generated: set xvysztwktt, 1 case. Do not edit by hand.
enum StageConstructBuffer : int8_t { stage_construct_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageConstructCase {
    const char* name{};
    StageConstructRef self{};
    StageConstructRef result{};
    /// Index into stage_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageConstructCase stage_construct_cases[] = {
    {"filled", {stage_construct_storage, 0}, {stage_construct_storage, 0}, 0, 12, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StageConstructChange stage_construct_changes[] = {
    {stage_construct_storage, 0, 0x10},
    {stage_construct_storage, 1, 0x6e},
    {stage_construct_storage, 2, 0x9e},
    {stage_construct_storage, 3, 0x00},
    {stage_construct_storage, 121, 0x02},
    {stage_construct_storage, 122, 0x00},
    {stage_construct_storage, 123, 0x00},
    {stage_construct_storage, 124, 0x00},
    {stage_construct_storage, 125, 0xff},
    {stage_construct_storage, 126, 0xff},
    {stage_construct_storage, 127, 0xff},
    {stage_construct_storage, 128, 0xff},
};

enum StageConstructCalled : uint8_t {
    stage_construct_calls_gadget,
    stage_construct_calls_set_count,
    stage_construct_calls_set_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageConstructCall {
    StageConstructCalled called{};
    uint8_t argument_count{};
    StageConstructRef arguments[2]{};
    StageConstructRef result{};
};

inline constexpr StageConstructCall stage_construct_calls[] = {
    {stage_construct_calls_gadget, 1, {{stage_construct_storage, 0}}, {-1, 0}},
    {stage_construct_calls_set_count, 2, {{stage_construct_storage, 0}, {-1, 3}}, {-1, 0}},
    {stage_construct_calls_set_state, 2, {{stage_construct_storage, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases xvysztwktt.

// Reference cases, generated: set jyqnjnqtkq, 2 cases. Do not edit by hand.
enum EditConstructBuffer : int8_t { edit_construct_storage, edit_construct_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditConstructCase {
    const char* name{};
    EditConstructRef self{};
    EditConstructRef result{};
    /// Index into edit_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditConstructCase edit_construct_cases[] = {
    {"with text", {edit_construct_storage, 0}, {edit_construct_storage, 0}, 0, 25, 0, 4},
    {"no text", {edit_construct_storage, 0}, {edit_construct_storage, 0}, 25, 24, 4, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditConstructChange edit_construct_changes[] = {
    {edit_construct_storage, 0, 0x10},   {edit_construct_storage, 1, 0x0a},
    {edit_construct_storage, 2, 0xdd},   {edit_construct_storage, 3, 0x00},
    {edit_construct_storage, 121, 0x00}, {edit_construct_storage, 122, 0x11},
    {edit_construct_storage, 123, 0x00}, {edit_construct_storage, 124, 0x38},
    {edit_construct_storage, 125, 0x00}, {edit_construct_storage, 126, 0x00},
    {edit_construct_storage, 127, 0x00}, {edit_construct_storage, 128, 0x00},
    {edit_construct_storage, 129, 0x00}, {edit_construct_storage, 130, 0x00},
    {edit_construct_storage, 131, 0x00}, {edit_construct_storage, 132, 0x00},
    {edit_construct_storage, 133, 0x00}, {edit_construct_storage, 134, 0x00},
    {edit_construct_storage, 135, 0x00}, {edit_construct_storage, 136, 0x00},
    {edit_construct_storage, 137, 0x06}, {edit_construct_storage, 138, 0x00},
    {edit_construct_storage, 139, 0x00}, {edit_construct_storage, 140, 0x00},
    {edit_construct_text, 0, 0x00},      {edit_construct_storage, 0, 0x10},
    {edit_construct_storage, 1, 0x0a},   {edit_construct_storage, 2, 0xdd},
    {edit_construct_storage, 3, 0x00},   {edit_construct_storage, 121, 0x00},
    {edit_construct_storage, 122, 0x00}, {edit_construct_storage, 123, 0x00},
    {edit_construct_storage, 124, 0x00}, {edit_construct_storage, 125, 0x00},
    {edit_construct_storage, 126, 0x00}, {edit_construct_storage, 127, 0x00},
    {edit_construct_storage, 128, 0x00}, {edit_construct_storage, 129, 0x00},
    {edit_construct_storage, 130, 0x00}, {edit_construct_storage, 131, 0x00},
    {edit_construct_storage, 132, 0x00}, {edit_construct_storage, 133, 0x00},
    {edit_construct_storage, 134, 0x00}, {edit_construct_storage, 135, 0x00},
    {edit_construct_storage, 136, 0x00}, {edit_construct_storage, 137, 0x06},
    {edit_construct_storage, 138, 0x00}, {edit_construct_storage, 139, 0x00},
    {edit_construct_storage, 140, 0x00},
};

enum EditConstructCalled : uint8_t {
    edit_construct_calls_gadget,
    edit_construct_calls_text_block,
    edit_construct_calls_set_count,
    edit_construct_calls_set_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditConstructCall {
    EditConstructCalled called{};
    uint8_t argument_count{};
    EditConstructRef arguments[2]{};
    EditConstructRef result{};
};

inline constexpr EditConstructCall edit_construct_calls[] = {
    {edit_construct_calls_gadget, 1, {{edit_construct_storage, 0}}, {-1, 0}},
    {edit_construct_calls_text_block, 1, {{-1, 128}}, {edit_construct_text, 0}},
    {edit_construct_calls_set_count, 2, {{edit_construct_storage, 0}, {-1, 2}}, {-1, 0}},
    {edit_construct_calls_set_state, 2, {{edit_construct_storage, 0}, {-1, 1}}, {-1, 0}},
    {edit_construct_calls_gadget, 1, {{edit_construct_storage, 0}}, {-1, 0}},
    {edit_construct_calls_text_block, 1, {{-1, 128}}, {-1, 0}},
    {edit_construct_calls_set_count, 2, {{edit_construct_storage, 0}, {-1, 2}}, {-1, 0}},
    {edit_construct_calls_set_state, 2, {{edit_construct_storage, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases jyqnjnqtkq.

// Reference cases, generated: set gntykynzgs, 2 cases. Do not edit by hand.
enum EditDestroyBuffer : int8_t { edit_destroy_storage, edit_destroy_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditDestroyCase {
    const char* name{};
    EditDestroyRef self{};
    EditDestroyRef storage_text{};
    /// Index into edit_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditDestroyCase edit_destroy_cases[] = {
    {"with text", {edit_destroy_storage, 0}, {edit_destroy_text, 0}, 0, 4, 0, 2},
    {"no text", {edit_destroy_storage, 0}, {-1, 0}, 4, 4, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditDestroyChange edit_destroy_changes[] = {
    {edit_destroy_storage, 0, 0x10},
    {edit_destroy_storage, 1, 0x0a},
    {edit_destroy_storage, 2, 0xdd},
    {edit_destroy_storage, 3, 0x00},
    {edit_destroy_storage, 0, 0x10},
    {edit_destroy_storage, 1, 0x0a},
    {edit_destroy_storage, 2, 0xdd},
    {edit_destroy_storage, 3, 0x00},
};

enum EditDestroyCalled : uint8_t { edit_destroy_calls_release, edit_destroy_calls_gadget };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditDestroyCall {
    EditDestroyCalled called{};
    uint8_t argument_count{};
    EditDestroyRef arguments[1]{};
    EditDestroyRef result{};
};

inline constexpr EditDestroyCall edit_destroy_calls[] = {
    {edit_destroy_calls_release, 1, {{edit_destroy_text, 0}}, {-1, 0}},
    {edit_destroy_calls_gadget, 1, {{edit_destroy_storage, 0}}, {-1, 0}},
    {edit_destroy_calls_gadget, 1, {{edit_destroy_storage, 0}}, {-1, 0}},
};
// End of reference cases gntykynzgs.

// Reference cases, generated: set ysytnyzhtx, 2 cases. Do not edit by hand.
enum SbuttonLoadBuffer : int8_t { sbutton_load_button, sbutton_load_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SbuttonLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SbuttonLoadCase {
    const char* name{};
    SbuttonLoadRef self{};
    SbuttonLoadRef out{};
    SbuttonLoadRef result{};
    /// Index into sbutton_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SbuttonLoadCase sbutton_load_cases[] = {
    {"filled", {sbutton_load_button, 0}, {sbutton_load_stream, 0}, {sbutton_load_button, 0}, 0, 2},
    {"stream absent", {sbutton_load_button, 0}, {-1, 0}, {sbutton_load_button, 0}, 2, 2},
};

enum SbuttonLoadCalled : uint8_t { sbutton_load_calls_read, sbutton_load_calls_focus };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SbuttonLoadCall {
    SbuttonLoadCalled called{};
    uint8_t argument_count{};
    SbuttonLoadRef arguments[2]{};
    SbuttonLoadRef result{};
};

inline constexpr SbuttonLoadCall sbutton_load_calls[] = {
    {sbutton_load_calls_read, 2, {{sbutton_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {sbutton_load_calls_focus, 2, {{sbutton_load_button, 0}, {sbutton_load_stream, 0}}, {-1, 0}},
    {sbutton_load_calls_read, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {sbutton_load_calls_focus, 2, {{sbutton_load_button, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases ysytnyzhtx.

// Reference cases, generated: set qxynyrjmjq, 3 cases. Do not edit by hand.
enum StageLoadBuffer : int8_t { stage_load_button, stage_load_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageLoadCase {
    const char* name{};
    StageLoadRef self{};
    StageLoadRef out{};
    StageLoadRef result{};
    /// Index into stage_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageLoadCase stage_load_cases[] = {
    {"twenty one",
     {stage_load_button, 0},
     {stage_load_stream, 0},
     {stage_load_button, 0},
     0,
     8,
     0,
     4},
    {"three", {stage_load_button, 0}, {stage_load_stream, 0}, {stage_load_button, 0}, 8, 8, 4, 4},
    {"stream absent", {stage_load_button, 0}, {-1, 0}, {stage_load_button, 0}, 16, 8, 8, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StageLoadChange stage_load_changes[] = {
    {stage_load_button, 121, 0x15}, {stage_load_button, 122, 0x00}, {stage_load_button, 123, 0x00},
    {stage_load_button, 124, 0x00}, {stage_load_button, 125, 0x15}, {stage_load_button, 126, 0x00},
    {stage_load_button, 127, 0x00}, {stage_load_button, 128, 0x00}, {stage_load_button, 121, 0x03},
    {stage_load_button, 122, 0x00}, {stage_load_button, 123, 0x00}, {stage_load_button, 124, 0x00},
    {stage_load_button, 125, 0x03}, {stage_load_button, 126, 0x00}, {stage_load_button, 127, 0x00},
    {stage_load_button, 128, 0x00}, {stage_load_button, 121, 0x15}, {stage_load_button, 122, 0x00},
    {stage_load_button, 123, 0x00}, {stage_load_button, 124, 0x00}, {stage_load_button, 125, 0x15},
    {stage_load_button, 126, 0x00}, {stage_load_button, 127, 0x00}, {stage_load_button, 128, 0x00},
};

enum StageLoadCalled : uint8_t { stage_load_calls_read, stage_load_calls_gadget };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageLoadCall {
    StageLoadCalled called{};
    uint8_t argument_count{};
    StageLoadRef arguments[2]{};
    StageLoadRef result{};
};

inline constexpr StageLoadCall stage_load_calls[] = {
    {stage_load_calls_read, 2, {{stage_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {stage_load_calls_read, 2, {{stage_load_stream, 0}, {stage_load_button, 121}}, {-1, 0}},
    {stage_load_calls_read, 2, {{stage_load_stream, 0}, {stage_load_button, 125}}, {-1, 0}},
    {stage_load_calls_gadget, 2, {{stage_load_button, 0}, {stage_load_stream, 0}}, {-1, 0}},
    {stage_load_calls_read, 2, {{stage_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {stage_load_calls_read, 2, {{stage_load_stream, 0}, {stage_load_button, 121}}, {-1, 0}},
    {stage_load_calls_read, 2, {{stage_load_stream, 0}, {stage_load_button, 125}}, {-1, 0}},
    {stage_load_calls_gadget, 2, {{stage_load_button, 0}, {stage_load_stream, 0}}, {-1, 0}},
    {stage_load_calls_read, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {stage_load_calls_read, 2, {{-1, 0}, {stage_load_button, 121}}, {-1, 0}},
    {stage_load_calls_read, 2, {{-1, 0}, {stage_load_button, 125}}, {-1, 0}},
    {stage_load_calls_gadget, 2, {{stage_load_button, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qxynyrjmjq.

// Reference cases, generated: set yhpyqvjxkq, 2 cases. Do not edit by hand.
enum EditLoadBuffer : int8_t { edit_load_box, edit_load_text, edit_load_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditLoadCase {
    const char* name{};
    EditLoadRef self{};
    EditLoadRef out{};
    EditLoadRef result{};
    /// Index into edit_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditLoadCase edit_load_cases[] = {
    {"seven", {edit_load_box, 0}, {edit_load_stream, 0}, {edit_load_box, 0}, 0, 21, 0, 10},
    {"three", {edit_load_box, 0}, {edit_load_stream, 0}, {edit_load_box, 0}, 21, 21, 10, 10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditLoadChange edit_load_changes[] = {
    {edit_load_box, 121, 0x00}, {edit_load_box, 122, 0x11}, {edit_load_box, 123, 0x00},
    {edit_load_box, 124, 0x38}, {edit_load_box, 125, 0x07}, {edit_load_box, 126, 0x00},
    {edit_load_box, 127, 0x00}, {edit_load_box, 128, 0x00}, {edit_load_box, 129, 0x07},
    {edit_load_box, 130, 0x00}, {edit_load_box, 131, 0x00}, {edit_load_box, 132, 0x00},
    {edit_load_box, 133, 0x07}, {edit_load_box, 134, 0x00}, {edit_load_box, 135, 0x00},
    {edit_load_box, 136, 0x00}, {edit_load_box, 137, 0x07}, {edit_load_box, 138, 0x00},
    {edit_load_box, 139, 0x00}, {edit_load_box, 140, 0x00}, {edit_load_text, 7, 0x00},
    {edit_load_box, 121, 0x00}, {edit_load_box, 122, 0x11}, {edit_load_box, 123, 0x00},
    {edit_load_box, 124, 0x38}, {edit_load_box, 125, 0x03}, {edit_load_box, 126, 0x00},
    {edit_load_box, 127, 0x00}, {edit_load_box, 128, 0x00}, {edit_load_box, 129, 0x03},
    {edit_load_box, 130, 0x00}, {edit_load_box, 131, 0x00}, {edit_load_box, 132, 0x00},
    {edit_load_box, 133, 0x03}, {edit_load_box, 134, 0x00}, {edit_load_box, 135, 0x00},
    {edit_load_box, 136, 0x00}, {edit_load_box, 137, 0x03}, {edit_load_box, 138, 0x00},
    {edit_load_box, 139, 0x00}, {edit_load_box, 140, 0x00}, {edit_load_text, 3, 0x00},
};

enum EditLoadCalled : uint8_t {
    edit_load_calls_read,
    edit_load_calls_text_block,
    edit_load_calls_prepare,
    edit_load_calls_copy,
    edit_load_calls_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditLoadCall {
    EditLoadCalled called{};
    uint8_t argument_count{};
    EditLoadRef arguments[3]{};
    EditLoadRef result{};
};

inline constexpr EditLoadCall edit_load_calls[] = {
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {edit_load_calls_text_block, 1, {{-1, 128}}, {edit_load_text, 0}},
    {edit_load_calls_prepare, 3, {{edit_load_stream, 0}, {-1, 2147483647}, {-1, 32}}, {-1, 0}},
    {edit_load_calls_copy, 3, {{edit_load_stream, 0}, {edit_load_text, 0}, {-1, 7}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 125}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 129}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 133}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 137}}, {-1, 0}},
    {edit_load_calls_gadget, 2, {{edit_load_box, 0}, {edit_load_stream, 0}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {edit_load_calls_text_block, 1, {{-1, 128}}, {edit_load_text, 0}},
    {edit_load_calls_prepare, 3, {{edit_load_stream, 0}, {-1, 2147483647}, {-1, 32}}, {-1, 0}},
    {edit_load_calls_copy, 3, {{edit_load_stream, 0}, {edit_load_text, 0}, {-1, 3}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 125}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 129}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 133}}, {-1, 0}},
    {edit_load_calls_read, 2, {{edit_load_stream, 0}, {edit_load_box, 137}}, {-1, 0}},
    {edit_load_calls_gadget, 2, {{edit_load_box, 0}, {edit_load_stream, 0}}, {-1, 0}},
};
// End of reference cases yhpyqvjxkq.

// Reference cases, generated: set vwvwxhmxjt, 11 cases. Do not edit by hand.
enum StateIndexBuffer : int8_t { state_index_box, state_index_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateIndexCase {
    const char* name{};
    StateIndexRef self{};
    StateIndexRef label{};
    int32_t box_state_count{};
    int32_t result{};
};

inline constexpr StateIndexCase state_index_cases[] = {
    {"null label", {state_index_box, 0}, {-1, 0}, 2, -1},
    {"empty count", {state_index_box, 0}, {state_index_text, 0}, 0, -1},
    {"disabled", {state_index_box, 0}, {state_index_text, 0}, 2, 0},
    {"enabled", {state_index_box, 0}, {state_index_text, 0}, 2, 1},
    {"enabled hidden by count", {state_index_box, 0}, {state_index_text, 0}, 1, -1},
    {"other", {state_index_box, 0}, {state_index_text, 0}, 2, -1},
    {"empty text", {state_index_box, 0}, {state_index_text, 0}, 2, -1},
    {"prefix", {state_index_box, 0}, {state_index_text, 0}, 2, -1},
    {"second byte differs", {state_index_box, 0}, {state_index_text, 0}, 2, -1},
    {"longer", {state_index_box, 0}, {state_index_text, 0}, 2, -1},
    {"first byte differs", {state_index_box, 0}, {state_index_text, 0}, 2, -1},
};
// End of reference cases vwvwxhmxjt.

// Reference cases, generated: set vqqtphxkxs, 8 cases. Do not edit by hand.
enum StateNameBuffer : int8_t { state_name_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateNameCase {
    const char* name{};
    StateNameRef self{};
    int32_t index{};
    int32_t box_state_count{};
    uint32_t result{};
};

inline constexpr StateNameCase state_name_cases[] = {
    {"negative", {state_name_box, 0}, -1, 2, 0u},
    {"below zero far", {state_name_box, 0}, -100, 2, 0u},
    {"zero", {state_name_box, 0}, 0, 2, 10442256u},
    {"one", {state_name_box, 0}, 1, 2, 16056592u},
    {"at count", {state_name_box, 0}, 2, 2, 0u},
    {"above count", {state_name_box, 0}, 3, 2, 0u},
    {"count zero", {state_name_box, 0}, 0, 0, 0u},
    {"count one rejects enabled", {state_name_box, 0}, 1, 1, 0u},
};
// End of reference cases vqqtphxkxs.

// Reference cases, generated: set hzmrmqnkwk, 8 cases. Do not edit by hand.
enum SbuttonWriteBuffer : int8_t {
    sbutton_write_button,
    sbutton_write_stream,
    sbutton_write_head,
    sbutton_write_held,
    sbutton_write_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SbuttonWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SbuttonWriteCase {
    const char* name{};
    SbuttonWriteRef self{};
    SbuttonWriteRef out{};
    SbuttonWriteRef stream_calls{};
    uint32_t stream_state{};
    SbuttonWriteRef stream_buffer{};
    uint32_t stream_state_at_8{};
    SbuttonWriteRef stream_buffer_at_44{};
    int32_t head_adjust{};
    SbuttonWriteRef held_vt{};
    uint32_t slot_put{};
    /// Index into sbutton_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SbuttonWriteCase sbutton_write_cases[] = {
    {"already failed",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     2u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     0,
     4},
    {"position rejected",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     0u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     4,
     6},
    {"position accepted",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     0u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     10,
     5},
    {"position other",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     0u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     15,
     5},
    {"state bit kept",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     256u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     20,
     6},
    {"low bit still asks",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     1u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     26,
     6},
    {"bit two skips",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     4u,
     {sbutton_write_held, 0},
     0u,
     {-1, 0},
     0,
     {sbutton_write_slot, 0},
     8900624u,
     32,
     4},
    {"adjusted",
     {sbutton_write_button, 0},
     {sbutton_write_stream, 0},
     {sbutton_write_head, 0},
     0u,
     {-1, 0},
     0u,
     {sbutton_write_held, 0},
     4,
     {sbutton_write_slot, 0},
     8900624u,
     36,
     6},
};

enum SbuttonWriteCalled : uint8_t {
    sbutton_write_calls_number,
    sbutton_write_calls_space,
    sbutton_write_calls_byte,
    sbutton_write_calls_position,
    sbutton_write_calls_report,
    sbutton_write_calls_focus
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SbuttonWriteCall {
    SbuttonWriteCalled called{};
    uint8_t argument_count{};
    SbuttonWriteRef arguments[3]{};
    SbuttonWriteRef result{};
};

inline constexpr SbuttonWriteCall sbutton_write_calls[] = {
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_position, 1, {{sbutton_write_held, 0}}, {-1, 4294967295}},
    {sbutton_write_calls_report, 3, {{sbutton_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_position, 1, {{sbutton_write_held, 0}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_position, 1, {{sbutton_write_held, 0}}, {-1, 4294967294}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_position, 1, {{sbutton_write_held, 0}}, {-1, 4294967295}},
    {sbutton_write_calls_report, 3, {{sbutton_write_stream, 0}, {-1, 260}, {-1, 0}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_position, 1, {{sbutton_write_held, 0}}, {-1, 4294967295}},
    {sbutton_write_calls_report, 3, {{sbutton_write_stream, 0}, {-1, 5}, {-1, 0}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
    {sbutton_write_calls_number,
     2,
     {{sbutton_write_stream, 0}, {-1, 1}},
     {sbutton_write_stream, 0}},
    {sbutton_write_calls_space, 2, {{sbutton_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {sbutton_write_calls_byte, 2, {{sbutton_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {sbutton_write_calls_position, 1, {{sbutton_write_held, 0}}, {-1, 4294967295}},
    {sbutton_write_calls_report, 3, {{sbutton_write_stream, 4}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {sbutton_write_calls_focus, 2, {{sbutton_write_button, 0}, {sbutton_write_stream, 0}}, {-1, 0}},
};
// End of reference cases hzmrmqnkwk.

// Reference cases, generated: set yhhtxngstq, 3 cases. Do not edit by hand.
enum StageSaveBuffer : int8_t {
    stage_save_button,
    stage_save_stream,
    stage_save_head,
    stage_save_held,
    stage_save_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageSaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageSaveCase {
    const char* name{};
    StageSaveRef self{};
    StageSaveRef out{};
    int32_t button_latched_state{};
    int32_t button_latched_text{};
    StageSaveRef stream_calls{};
    uint32_t stream_state{};
    StageSaveRef stream_buffer{};
    int32_t head_adjust{};
    StageSaveRef held_vt{};
    uint32_t slot_put{};
    /// Index into stage_save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageSaveCase stage_save_cases[] = {
    {"latched",
     {stage_save_button, 0},
     {stage_save_stream, 0},
     7,
     -1,
     {stage_save_head, 0},
     2u,
     {stage_save_held, 0},
     0,
     {stage_save_slot, 0},
     8900624u,
     0,
     8},
    {"other values",
     {stage_save_button, 0},
     {stage_save_stream, 0},
     4,
     5,
     {stage_save_head, 0},
     0u,
     {stage_save_held, 0},
     0,
     {stage_save_slot, 0},
     8900624u,
     8,
     10},
    {"position accepted",
     {stage_save_button, 0},
     {stage_save_stream, 0},
     7,
     -1,
     {stage_save_head, 0},
     0u,
     {stage_save_held, 0},
     0,
     {stage_save_slot, 0},
     8900624u,
     18,
     9},
};

enum StageSaveCalled : uint8_t {
    stage_save_calls_number,
    stage_save_calls_space,
    stage_save_calls_byte,
    stage_save_calls_position,
    stage_save_calls_report,
    stage_save_calls_check
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageSaveCall {
    StageSaveCalled called{};
    uint8_t argument_count{};
    StageSaveRef arguments[3]{};
    StageSaveRef result{};
};

inline constexpr StageSaveCall stage_save_calls[] = {
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 1}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 7}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_number,
     2,
     {{stage_save_stream, 0}, {-1, 4294967295}},
     {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_byte, 2, {{stage_save_stream, 0}, {-1, 10}}, {stage_save_stream, 0}},
    {stage_save_calls_check, 2, {{stage_save_button, 0}, {stage_save_stream, 0}}, {-1, 0}},
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 1}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 4}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 5}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_byte, 2, {{stage_save_stream, 0}, {-1, 10}}, {stage_save_stream, 0}},
    {stage_save_calls_position, 1, {{stage_save_held, 0}}, {-1, 4294967295}},
    {stage_save_calls_report, 3, {{stage_save_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {stage_save_calls_check, 2, {{stage_save_button, 0}, {stage_save_stream, 0}}, {-1, 0}},
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 1}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_number, 2, {{stage_save_stream, 0}, {-1, 7}}, {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_number,
     2,
     {{stage_save_stream, 0}, {-1, 4294967295}},
     {stage_save_stream, 0}},
    {stage_save_calls_space, 2, {{stage_save_stream, 0}, {-1, 32}}, {stage_save_stream, 0}},
    {stage_save_calls_byte, 2, {{stage_save_stream, 0}, {-1, 10}}, {stage_save_stream, 0}},
    {stage_save_calls_position, 1, {{stage_save_held, 0}}, {-1, 0}},
    {stage_save_calls_check, 2, {{stage_save_button, 0}, {stage_save_stream, 0}}, {-1, 0}},
};
// End of reference cases yhhtxngstq.

// Reference cases, generated: set mspqthsqwk, 2 cases. Do not edit by hand.
enum EditWriteBuffer : int8_t {
    edit_write_box,
    edit_write_text,
    edit_write_stream,
    edit_write_head,
    edit_write_held,
    edit_write_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditWriteCase {
    const char* name{};
    EditWriteRef self{};
    EditWriteRef out{};
    EditWriteRef box_text{};
    int32_t box_limit_index{};
    int32_t box_moving_index{};
    int32_t box_pixel_measure{};
    int32_t box_inset{};
    EditWriteRef stream_calls{};
    uint32_t stream_state{};
    EditWriteRef stream_buffer{};
    int32_t head_adjust{};
    EditWriteRef held_vt{};
    uint32_t slot_put{};
    /// Index into edit_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditWriteCase edit_write_cases[] = {
    {"two characters",
     {edit_write_box, 0},
     {edit_write_stream, 0},
     {edit_write_text, 0},
     2,
     1,
     4,
     6,
     {edit_write_head, 0},
     2u,
     {edit_write_held, 0},
     0,
     {edit_write_slot, 0},
     8900624u,
     0,
     16},
    {"empty",
     {edit_write_box, 0},
     {edit_write_stream, 0},
     {edit_write_text, 0},
     0,
     0,
     0,
     6,
     {edit_write_head, 0},
     0u,
     {edit_write_held, 0},
     0,
     {edit_write_slot, 0},
     8900624u,
     16,
     18},
};

enum EditWriteCalled : uint8_t {
    edit_write_calls_number,
    edit_write_calls_space,
    edit_write_calls_length,
    edit_write_calls_text,
    edit_write_calls_byte,
    edit_write_calls_position,
    edit_write_calls_report,
    edit_write_calls_check
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditWriteCall {
    EditWriteCalled called{};
    uint8_t argument_count{};
    EditWriteRef arguments[3]{};
    EditWriteRef result{};
};

inline constexpr EditWriteCall edit_write_calls[] = {
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 1}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_length, 2, {{edit_write_stream, 0}, {-1, 2}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_text,
     2,
     {{edit_write_stream, 0}, {edit_write_text, 0}},
     {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 2}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 1}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 4}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 6}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_byte, 2, {{edit_write_stream, 0}, {-1, 10}}, {edit_write_stream, 0}},
    {edit_write_calls_check, 2, {{edit_write_box, 0}, {edit_write_stream, 0}}, {-1, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 1}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_length, 2, {{edit_write_stream, 0}, {-1, 0}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_text,
     2,
     {{edit_write_stream, 0}, {edit_write_text, 0}},
     {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 0}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 0}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 0}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_number, 2, {{edit_write_stream, 0}, {-1, 6}}, {edit_write_stream, 0}},
    {edit_write_calls_space, 2, {{edit_write_stream, 0}, {-1, 32}}, {edit_write_stream, 0}},
    {edit_write_calls_byte, 2, {{edit_write_stream, 0}, {-1, 10}}, {edit_write_stream, 0}},
    {edit_write_calls_position, 1, {{edit_write_held, 0}}, {-1, 4294967295}},
    {edit_write_calls_report, 3, {{edit_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {edit_write_calls_check, 2, {{edit_write_box, 0}, {edit_write_stream, 0}}, {-1, 0}},
};
// End of reference cases mspqthsqwk.

// Reference cases, generated: set sxrjtyvjpg, 4 cases. Do not edit by hand.
enum DockBarClassNameBuffer : int8_t { dock_bar_class_name_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DockBarClassNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DockBarClassNameCase {
    const char* name{};
    DockBarClassNameRef asked{};
    int32_t result{};
};

inline constexpr DockBarClassNameCase dock_bar_class_name_cases[] = {
    {"match", {dock_bar_class_name_label, 0}, 1},
    {"other", {dock_bar_class_name_label, 0}, -256},
    {"empty", {dock_bar_class_name_label, 0}, 0},
    {"absent", {-1, 0}, 0},
};
// End of reference cases sxrjtyvjpg.

// Reference cases, generated: set nztmvvgwnm, 2 cases. Do not edit by hand.
enum ForwardDownBuffer : int8_t { forward_down_object, forward_down_table, forward_down_note };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ForwardDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ForwardDownCase {
    const char* name{};
    ForwardDownRef self{};
    ForwardDownRef event{};
    ForwardDownRef object_table{};
    uint32_t table_slot{};
    int32_t result{};
    /// Index into forward_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ForwardDownCase forward_down_cases[] = {
    {"with message",
     {forward_down_object, 0},
     {forward_down_note, 0},
     {forward_down_table, 0},
     8900624u,
     7,
     0,
     1},
    {"no message", {forward_down_object, 0}, {-1, 0}, {forward_down_table, 0}, 8900624u, 7, 1, 1},
};

enum ForwardDownCalled : uint8_t { forward_down_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ForwardDownCall {
    ForwardDownCalled called{};
    uint8_t argument_count{};
    ForwardDownRef arguments[2]{};
    ForwardDownRef result{};
};

inline constexpr ForwardDownCall forward_down_calls[] = {
    {forward_down_calls_slot, 2, {{forward_down_object, 0}, {forward_down_note, 0}}, {-1, 7}},
    {forward_down_calls_slot, 2, {{forward_down_object, 0}, {-1, 0}}, {-1, 7}},
};

// End of reference cases nztmvvgwnm.
// Reference cases, generated: set ppymttnwmp, 2 cases. Do not edit by hand.
enum StageLeftDoubleBuffer : int8_t {
    stage_left_double_object,
    stage_left_double_table,
    stage_left_double_note
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageLeftDoubleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageLeftDoubleCase {
    const char* name{};
    StageLeftDoubleRef self{};
    StageLeftDoubleRef event{};
    StageLeftDoubleRef object_table{};
    uint32_t table_slot{};
    int32_t result{};
    /// Index into stage_left_double_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageLeftDoubleCase stage_left_double_cases[] = {
    {"with message",
     {stage_left_double_object, 0},
     {stage_left_double_note, 0},
     {stage_left_double_table, 0},
     8900624u,
     7,
     0,
     1},
    {"no message",
     {stage_left_double_object, 0},
     {-1, 0},
     {stage_left_double_table, 0},
     8900624u,
     7,
     1,
     1},
};

enum StageLeftDoubleCalled : uint8_t { stage_left_double_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageLeftDoubleCall {
    StageLeftDoubleCalled called{};
    uint8_t argument_count{};
    StageLeftDoubleRef arguments[2]{};
    StageLeftDoubleRef result{};
};

inline constexpr StageLeftDoubleCall stage_left_double_calls[] = {
    {stage_left_double_calls_slot,
     2,
     {{stage_left_double_object, 0}, {stage_left_double_note, 0}},
     {-1, 7}},
    {stage_left_double_calls_slot, 2, {{stage_left_double_object, 0}, {-1, 0}}, {-1, 7}},
};

// End of reference cases ppymttnwmp.
// Reference cases, generated: set tgwkpssmhk, 2 cases. Do not edit by hand.
enum StageRightDownBuffer : int8_t {
    stage_right_down_object,
    stage_right_down_table,
    stage_right_down_note
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageRightDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageRightDownCase {
    const char* name{};
    StageRightDownRef self{};
    StageRightDownRef event{};
    StageRightDownRef object_table{};
    uint32_t table_slot{};
    int32_t result{};
    /// Index into stage_right_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageRightDownCase stage_right_down_cases[] = {
    {"with message",
     {stage_right_down_object, 0},
     {stage_right_down_note, 0},
     {stage_right_down_table, 0},
     8900624u,
     7,
     0,
     1},
    {"no message",
     {stage_right_down_object, 0},
     {-1, 0},
     {stage_right_down_table, 0},
     8900624u,
     7,
     1,
     1},
};

enum StageRightDownCalled : uint8_t { stage_right_down_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageRightDownCall {
    StageRightDownCalled called{};
    uint8_t argument_count{};
    StageRightDownRef arguments[2]{};
    StageRightDownRef result{};
};

inline constexpr StageRightDownCall stage_right_down_calls[] = {
    {stage_right_down_calls_slot,
     2,
     {{stage_right_down_object, 0}, {stage_right_down_note, 0}},
     {-1, 7}},
    {stage_right_down_calls_slot, 2, {{stage_right_down_object, 0}, {-1, 0}}, {-1, 7}},
};

// End of reference cases tgwkpssmhk.
// Reference cases, generated: set hnykxhptpw, 2 cases. Do not edit by hand.
enum StageRightUpBuffer : int8_t {
    stage_right_up_object,
    stage_right_up_table,
    stage_right_up_note
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageRightUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageRightUpCase {
    const char* name{};
    StageRightUpRef self{};
    StageRightUpRef event{};
    StageRightUpRef object_table{};
    uint32_t table_slot{};
    int32_t result{};
    /// Index into stage_right_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageRightUpCase stage_right_up_cases[] = {
    {"with message",
     {stage_right_up_object, 0},
     {stage_right_up_note, 0},
     {stage_right_up_table, 0},
     8900624u,
     0,
     0,
     1},
    {"no message",
     {stage_right_up_object, 0},
     {-1, 0},
     {stage_right_up_table, 0},
     8900624u,
     0,
     1,
     1},
};

enum StageRightUpCalled : uint8_t { stage_right_up_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageRightUpCall {
    StageRightUpCalled called{};
    uint8_t argument_count{};
    StageRightUpRef arguments[2]{};
    StageRightUpRef result{};
};

inline constexpr StageRightUpCall stage_right_up_calls[] = {
    {stage_right_up_calls_slot, 2, {{stage_right_up_object, 0}, {stage_right_up_note, 0}}, {-1, 0}},
    {stage_right_up_calls_slot, 2, {{stage_right_up_object, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases hnykxhptpw.
// Reference cases, generated: set mwhshstntz, 2 cases. Do not edit by hand.
enum StageRightDoubleBuffer : int8_t {
    stage_right_double_object,
    stage_right_double_table,
    stage_right_double_note
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageRightDoubleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageRightDoubleCase {
    const char* name{};
    StageRightDoubleRef self{};
    StageRightDoubleRef event{};
    StageRightDoubleRef object_table{};
    uint32_t table_slot{};
    int32_t result{};
    /// Index into stage_right_double_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageRightDoubleCase stage_right_double_cases[] = {
    {"with message",
     {stage_right_double_object, 0},
     {stage_right_double_note, 0},
     {stage_right_double_table, 0},
     8900624u,
     7,
     0,
     1},
    {"no message",
     {stage_right_double_object, 0},
     {-1, 0},
     {stage_right_double_table, 0},
     8900624u,
     7,
     1,
     1},
};

enum StageRightDoubleCalled : uint8_t { stage_right_double_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageRightDoubleCall {
    StageRightDoubleCalled called{};
    uint8_t argument_count{};
    StageRightDoubleRef arguments[2]{};
    StageRightDoubleRef result{};
};

inline constexpr StageRightDoubleCall stage_right_double_calls[] = {
    {stage_right_double_calls_slot,
     2,
     {{stage_right_double_object, 0}, {stage_right_double_note, 0}},
     {-1, 7}},
    {stage_right_double_calls_slot, 2, {{stage_right_double_object, 0}, {-1, 0}}, {-1, 7}},
};

// End of reference cases mwhshstntz.
// Reference cases, generated: set qgrvtvhszk, 4 cases. Do not edit by hand.
enum ScrollReleaseBuffer : int8_t { scroll_release_button, scroll_release_note };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScrollReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScrollReleaseCase {
    const char* name{};
    ScrollReleaseRef self{};
    ScrollReleaseRef event{};
    uint32_t button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t result{};
    /// Index into scroll_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scroll_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScrollReleaseCase scroll_release_cases[] = {
    {"no message", {scroll_release_button, 0}, {-1, 0}, 0u, 1, 3, 0, 0, 0, 0, 0},
    {"pressed", {scroll_release_button, 0}, {scroll_release_note, 0}, 0u, 1, 3, 1, 0, 1, 0, 1},
    {"resting", {scroll_release_button, 0}, {scroll_release_note, 0}, 0u, 0, 3, 1, 1, 0, 1, 1},
    {"other", {scroll_release_button, 0}, {scroll_release_note, 0}, 0u, 2, 3, 1, 1, 0, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScrollReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScrollReleaseChange scroll_release_changes[] = {
    {scroll_release_button, 60, 0x02},
};

enum ScrollReleaseCalled : uint8_t { scroll_release_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScrollReleaseCall {
    ScrollReleaseCalled called{};
    uint8_t argument_count{};
    ScrollReleaseRef arguments[1]{};
    ScrollReleaseRef result{};
};

inline constexpr ScrollReleaseCall scroll_release_calls[] = {
    {scroll_release_calls_release, 0, {}, {-1, 0}},
    {scroll_release_calls_release, 0, {}, {-1, 0}},
    {scroll_release_calls_release, 0, {}, {-1, 0}},
};

// End of reference cases qgrvtvhszk.
// Reference cases, generated: set vypxthnryr, 4 cases. Do not edit by hand.
enum ScrollMoveBuffer : int8_t { scroll_move_button, scroll_move_note };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScrollMoveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScrollMoveCase {
    const char* name{};
    ScrollMoveRef self{};
    ScrollMoveRef event{};
    uint32_t button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t note_x{};
    int32_t note_y{};
    uint32_t note_buttons{};
    int32_t result{};
    /// Index into scroll_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScrollMoveCase scroll_move_cases[] = {
    {"no message", {scroll_move_button, 0}, {-1, 0}, 0u, 1, 3, 0, 0, 0u, -1431699456, 0, 0},
    {"mask misses",
     {scroll_move_button, 0},
     {scroll_move_note, 0},
     0u,
     1,
     3,
     1,
     2,
     0u,
     -1431699455,
     0,
     0},
    {"captured elsewhere",
     {scroll_move_button, 0},
     {scroll_move_note, 0},
     0u,
     1,
     3,
     1,
     2,
     19u,
     1,
     0,
     1},
    {"disabled", {scroll_move_button, 0}, {scroll_move_note, 0}, 0u, 0, 3, 1, 2, 19u, 1, 1, 3},
};

enum ScrollMoveCalled : uint8_t {
    scroll_move_calls_captured,
    scroll_move_calls_release,
    scroll_move_calls_move
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScrollMoveCall {
    ScrollMoveCalled called{};
    uint8_t argument_count{};
    ScrollMoveRef arguments[2]{};
    ScrollMoveRef result{};
};

inline constexpr ScrollMoveCall scroll_move_calls[] = {
    {scroll_move_calls_captured, 0, {}, {-1, 0}},
    {scroll_move_calls_captured, 0, {}, {scroll_move_button, 0}},
    {scroll_move_calls_release, 0, {}, {-1, 0}},
    {scroll_move_calls_move, 2, {{scroll_move_button, 0}, {scroll_move_note, 0}}, {-1, 1}},
};

// End of reference cases vypxthnryr.
// Reference cases, generated: set xsptgyvjpr, 4 cases. Do not edit by hand.
enum EditBoxSetTextBuffer : int8_t {
    edit_box_set_text_box,
    edit_box_set_text_src,
    edit_box_set_text_dst
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxSetTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditBoxSetTextCase {
    const char* name{};
    EditBoxSetTextRef self{};
    EditBoxSetTextRef source{};
    int32_t box_width{};
    EditBoxSetTextRef box_text{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t box_inset{};
    /// Index into edit_box_set_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_box_set_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditBoxSetTextCase edit_box_set_text_cases[] = {
    {"absent",
     {edit_box_set_text_box, 0},
     {-1, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0},
    {"empty",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     0,
     1,
     0,
     1},
    {"short",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     1,
     130,
     1,
     1},
    {"kept",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     400,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     131,
     130,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditBoxSetTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditBoxSetTextChange edit_box_set_text_changes[] = {
    {edit_box_set_text_dst, 0, 0x00},   {edit_box_set_text_box, 125, 0x02},
    {edit_box_set_text_box, 129, 0x02}, {edit_box_set_text_dst, 0, 0x48},
    {edit_box_set_text_dst, 1, 0x69},   {edit_box_set_text_dst, 2, 0x00},
    {edit_box_set_text_dst, 3, 0x00},   {edit_box_set_text_dst, 4, 0x00},
    {edit_box_set_text_dst, 5, 0x00},   {edit_box_set_text_dst, 6, 0x00},
    {edit_box_set_text_dst, 7, 0x00},   {edit_box_set_text_dst, 8, 0x00},
    {edit_box_set_text_dst, 9, 0x00},   {edit_box_set_text_dst, 10, 0x00},
    {edit_box_set_text_dst, 11, 0x00},  {edit_box_set_text_dst, 12, 0x00},
    {edit_box_set_text_dst, 13, 0x00},  {edit_box_set_text_dst, 14, 0x00},
    {edit_box_set_text_dst, 15, 0x00},  {edit_box_set_text_dst, 16, 0x00},
    {edit_box_set_text_dst, 17, 0x00},  {edit_box_set_text_dst, 18, 0x00},
    {edit_box_set_text_dst, 19, 0x00},  {edit_box_set_text_dst, 20, 0x00},
    {edit_box_set_text_dst, 21, 0x00},  {edit_box_set_text_dst, 22, 0x00},
    {edit_box_set_text_dst, 23, 0x00},  {edit_box_set_text_dst, 24, 0x00},
    {edit_box_set_text_dst, 25, 0x00},  {edit_box_set_text_dst, 26, 0x00},
    {edit_box_set_text_dst, 27, 0x00},  {edit_box_set_text_dst, 28, 0x00},
    {edit_box_set_text_dst, 29, 0x00},  {edit_box_set_text_dst, 30, 0x00},
    {edit_box_set_text_dst, 31, 0x00},  {edit_box_set_text_dst, 32, 0x00},
    {edit_box_set_text_dst, 33, 0x00},  {edit_box_set_text_dst, 34, 0x00},
    {edit_box_set_text_dst, 35, 0x00},  {edit_box_set_text_dst, 36, 0x00},
    {edit_box_set_text_dst, 37, 0x00},  {edit_box_set_text_dst, 38, 0x00},
    {edit_box_set_text_dst, 39, 0x00},  {edit_box_set_text_dst, 40, 0x00},
    {edit_box_set_text_dst, 41, 0x00},  {edit_box_set_text_dst, 42, 0x00},
    {edit_box_set_text_dst, 43, 0x00},  {edit_box_set_text_dst, 44, 0x00},
    {edit_box_set_text_dst, 45, 0x00},  {edit_box_set_text_dst, 46, 0x00},
    {edit_box_set_text_dst, 47, 0x00},  {edit_box_set_text_dst, 48, 0x00},
    {edit_box_set_text_dst, 49, 0x00},  {edit_box_set_text_dst, 50, 0x00},
    {edit_box_set_text_dst, 51, 0x00},  {edit_box_set_text_dst, 52, 0x00},
    {edit_box_set_text_dst, 53, 0x00},  {edit_box_set_text_dst, 54, 0x00},
    {edit_box_set_text_dst, 55, 0x00},  {edit_box_set_text_dst, 56, 0x00},
    {edit_box_set_text_dst, 57, 0x00},  {edit_box_set_text_dst, 58, 0x00},
    {edit_box_set_text_dst, 59, 0x00},  {edit_box_set_text_dst, 60, 0x00},
    {edit_box_set_text_dst, 61, 0x00},  {edit_box_set_text_dst, 62, 0x00},
    {edit_box_set_text_dst, 63, 0x00},  {edit_box_set_text_dst, 64, 0x00},
    {edit_box_set_text_dst, 65, 0x00},  {edit_box_set_text_dst, 66, 0x00},
    {edit_box_set_text_dst, 67, 0x00},  {edit_box_set_text_dst, 68, 0x00},
    {edit_box_set_text_dst, 69, 0x00},  {edit_box_set_text_dst, 70, 0x00},
    {edit_box_set_text_dst, 71, 0x00},  {edit_box_set_text_dst, 72, 0x00},
    {edit_box_set_text_dst, 73, 0x00},  {edit_box_set_text_dst, 74, 0x00},
    {edit_box_set_text_dst, 75, 0x00},  {edit_box_set_text_dst, 76, 0x00},
    {edit_box_set_text_dst, 77, 0x00},  {edit_box_set_text_dst, 78, 0x00},
    {edit_box_set_text_dst, 79, 0x00},  {edit_box_set_text_dst, 80, 0x00},
    {edit_box_set_text_dst, 81, 0x00},  {edit_box_set_text_dst, 82, 0x00},
    {edit_box_set_text_dst, 83, 0x00},  {edit_box_set_text_dst, 84, 0x00},
    {edit_box_set_text_dst, 85, 0x00},  {edit_box_set_text_dst, 86, 0x00},
    {edit_box_set_text_dst, 87, 0x00},  {edit_box_set_text_dst, 88, 0x00},
    {edit_box_set_text_dst, 89, 0x00},  {edit_box_set_text_dst, 90, 0x00},
    {edit_box_set_text_dst, 91, 0x00},  {edit_box_set_text_dst, 92, 0x00},
    {edit_box_set_text_dst, 93, 0x00},  {edit_box_set_text_dst, 94, 0x00},
    {edit_box_set_text_dst, 95, 0x00},  {edit_box_set_text_dst, 96, 0x00},
    {edit_box_set_text_dst, 97, 0x00},  {edit_box_set_text_dst, 98, 0x00},
    {edit_box_set_text_dst, 99, 0x00},  {edit_box_set_text_dst, 100, 0x00},
    {edit_box_set_text_dst, 101, 0x00}, {edit_box_set_text_dst, 102, 0x00},
    {edit_box_set_text_dst, 103, 0x00}, {edit_box_set_text_dst, 104, 0x00},
    {edit_box_set_text_dst, 105, 0x00}, {edit_box_set_text_dst, 106, 0x00},
    {edit_box_set_text_dst, 107, 0x00}, {edit_box_set_text_dst, 108, 0x00},
    {edit_box_set_text_dst, 109, 0x00}, {edit_box_set_text_dst, 110, 0x00},
    {edit_box_set_text_dst, 111, 0x00}, {edit_box_set_text_dst, 112, 0x00},
    {edit_box_set_text_dst, 113, 0x00}, {edit_box_set_text_dst, 114, 0x00},
    {edit_box_set_text_dst, 115, 0x00}, {edit_box_set_text_dst, 116, 0x00},
    {edit_box_set_text_dst, 117, 0x00}, {edit_box_set_text_dst, 118, 0x00},
    {edit_box_set_text_dst, 119, 0x00}, {edit_box_set_text_dst, 120, 0x00},
    {edit_box_set_text_dst, 121, 0x00}, {edit_box_set_text_dst, 122, 0x00},
    {edit_box_set_text_dst, 123, 0x00}, {edit_box_set_text_dst, 124, 0x00},
    {edit_box_set_text_dst, 125, 0x00}, {edit_box_set_text_dst, 126, 0x00},
    {edit_box_set_text_dst, 127, 0x00}, {edit_box_set_text_box, 125, 0x82},
    {edit_box_set_text_box, 129, 0x82}, {edit_box_set_text_dst, 0, 0x41},
    {edit_box_set_text_dst, 1, 0x41},   {edit_box_set_text_dst, 2, 0x41},
    {edit_box_set_text_dst, 3, 0x41},   {edit_box_set_text_dst, 4, 0x41},
    {edit_box_set_text_dst, 5, 0x41},   {edit_box_set_text_dst, 6, 0x41},
    {edit_box_set_text_dst, 7, 0x41},   {edit_box_set_text_dst, 8, 0x41},
    {edit_box_set_text_dst, 9, 0x41},   {edit_box_set_text_dst, 10, 0x41},
    {edit_box_set_text_dst, 11, 0x41},  {edit_box_set_text_dst, 12, 0x41},
    {edit_box_set_text_dst, 13, 0x41},  {edit_box_set_text_dst, 14, 0x41},
    {edit_box_set_text_dst, 15, 0x41},  {edit_box_set_text_dst, 16, 0x41},
    {edit_box_set_text_dst, 17, 0x41},  {edit_box_set_text_dst, 18, 0x41},
    {edit_box_set_text_dst, 19, 0x41},  {edit_box_set_text_dst, 20, 0x41},
    {edit_box_set_text_dst, 21, 0x41},  {edit_box_set_text_dst, 22, 0x41},
    {edit_box_set_text_dst, 23, 0x41},  {edit_box_set_text_dst, 24, 0x41},
    {edit_box_set_text_dst, 25, 0x41},  {edit_box_set_text_dst, 26, 0x41},
    {edit_box_set_text_dst, 27, 0x41},  {edit_box_set_text_dst, 28, 0x41},
    {edit_box_set_text_dst, 29, 0x41},  {edit_box_set_text_dst, 30, 0x41},
    {edit_box_set_text_dst, 31, 0x41},  {edit_box_set_text_dst, 32, 0x41},
    {edit_box_set_text_dst, 33, 0x41},  {edit_box_set_text_dst, 34, 0x41},
    {edit_box_set_text_dst, 35, 0x41},  {edit_box_set_text_dst, 36, 0x41},
    {edit_box_set_text_dst, 37, 0x41},  {edit_box_set_text_dst, 38, 0x41},
    {edit_box_set_text_dst, 39, 0x41},  {edit_box_set_text_dst, 40, 0x41},
    {edit_box_set_text_dst, 41, 0x41},  {edit_box_set_text_dst, 42, 0x41},
    {edit_box_set_text_dst, 43, 0x41},  {edit_box_set_text_dst, 44, 0x41},
    {edit_box_set_text_dst, 45, 0x41},  {edit_box_set_text_dst, 46, 0x41},
    {edit_box_set_text_dst, 47, 0x41},  {edit_box_set_text_dst, 48, 0x41},
    {edit_box_set_text_dst, 49, 0x41},  {edit_box_set_text_dst, 50, 0x41},
    {edit_box_set_text_dst, 51, 0x41},  {edit_box_set_text_dst, 52, 0x41},
    {edit_box_set_text_dst, 53, 0x41},  {edit_box_set_text_dst, 54, 0x41},
    {edit_box_set_text_dst, 55, 0x41},  {edit_box_set_text_dst, 56, 0x41},
    {edit_box_set_text_dst, 57, 0x41},  {edit_box_set_text_dst, 58, 0x41},
    {edit_box_set_text_dst, 59, 0x41},  {edit_box_set_text_dst, 60, 0x41},
    {edit_box_set_text_dst, 61, 0x41},  {edit_box_set_text_dst, 62, 0x41},
    {edit_box_set_text_dst, 63, 0x41},  {edit_box_set_text_dst, 64, 0x41},
    {edit_box_set_text_dst, 65, 0x41},  {edit_box_set_text_dst, 66, 0x41},
    {edit_box_set_text_dst, 67, 0x41},  {edit_box_set_text_dst, 68, 0x41},
    {edit_box_set_text_dst, 69, 0x41},  {edit_box_set_text_dst, 70, 0x41},
    {edit_box_set_text_dst, 71, 0x41},  {edit_box_set_text_dst, 72, 0x41},
    {edit_box_set_text_dst, 73, 0x41},  {edit_box_set_text_dst, 74, 0x41},
    {edit_box_set_text_dst, 75, 0x41},  {edit_box_set_text_dst, 76, 0x41},
    {edit_box_set_text_dst, 77, 0x41},  {edit_box_set_text_dst, 78, 0x41},
    {edit_box_set_text_dst, 79, 0x41},  {edit_box_set_text_dst, 80, 0x41},
    {edit_box_set_text_dst, 81, 0x41},  {edit_box_set_text_dst, 82, 0x41},
    {edit_box_set_text_dst, 83, 0x41},  {edit_box_set_text_dst, 84, 0x41},
    {edit_box_set_text_dst, 85, 0x41},  {edit_box_set_text_dst, 86, 0x41},
    {edit_box_set_text_dst, 87, 0x41},  {edit_box_set_text_dst, 88, 0x41},
    {edit_box_set_text_dst, 89, 0x41},  {edit_box_set_text_dst, 90, 0x41},
    {edit_box_set_text_dst, 91, 0x41},  {edit_box_set_text_dst, 92, 0x41},
    {edit_box_set_text_dst, 93, 0x41},  {edit_box_set_text_dst, 94, 0x41},
    {edit_box_set_text_dst, 95, 0x41},  {edit_box_set_text_dst, 96, 0x41},
    {edit_box_set_text_dst, 97, 0x41},  {edit_box_set_text_dst, 98, 0x41},
    {edit_box_set_text_dst, 99, 0x41},  {edit_box_set_text_dst, 100, 0x41},
    {edit_box_set_text_dst, 101, 0x41}, {edit_box_set_text_dst, 102, 0x41},
    {edit_box_set_text_dst, 103, 0x41}, {edit_box_set_text_dst, 104, 0x41},
    {edit_box_set_text_dst, 105, 0x41}, {edit_box_set_text_dst, 106, 0x41},
    {edit_box_set_text_dst, 107, 0x41}, {edit_box_set_text_dst, 108, 0x41},
    {edit_box_set_text_dst, 109, 0x41}, {edit_box_set_text_dst, 110, 0x41},
    {edit_box_set_text_dst, 111, 0x41}, {edit_box_set_text_dst, 112, 0x41},
    {edit_box_set_text_dst, 113, 0x41}, {edit_box_set_text_dst, 114, 0x41},
    {edit_box_set_text_dst, 115, 0x41}, {edit_box_set_text_dst, 116, 0x41},
    {edit_box_set_text_dst, 117, 0x41}, {edit_box_set_text_dst, 118, 0x41},
    {edit_box_set_text_dst, 119, 0x41}, {edit_box_set_text_dst, 120, 0x41},
    {edit_box_set_text_dst, 121, 0x41}, {edit_box_set_text_dst, 122, 0x41},
    {edit_box_set_text_dst, 123, 0x41}, {edit_box_set_text_dst, 124, 0x41},
    {edit_box_set_text_dst, 125, 0x41}, {edit_box_set_text_dst, 126, 0x41},
    {edit_box_set_text_dst, 127, 0x00},
};

enum EditBoxSetTextCalled : uint8_t {
    edit_box_set_text_calls_measure,
    edit_box_set_text_calls_erase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditBoxSetTextCall {
    EditBoxSetTextCalled called{};
    uint8_t argument_count{};
    EditBoxSetTextRef arguments[4]{};
    EditBoxSetTextRef result{};
};

inline constexpr EditBoxSetTextCall edit_box_set_text_calls[] = {
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
};
// End of reference cases xsptgyvjpr.

// Reference cases, generated: set twmyzpmxjh, 18 cases. Do not edit by hand.
enum EditBoxOnKeyBuffer : int8_t { edit_box_on_key_box, edit_box_on_key_note };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxOnKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditBoxOnKeyCase {
    const char* name{};
    EditBoxOnKeyRef self{};
    EditBoxOnKeyRef event{};
    uint32_t box_parent{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t note_key{};
    int32_t result{};
    /// Index into edit_box_on_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_box_on_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditBoxOnKeyCase edit_box_on_key_cases[] = {
    {"no message", {edit_box_on_key_box, 0}, {-1, 0}, 1u, 4, 2, 0, -1431699456, 0, 0, 0, 0},
    {"letter", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 65, 1, 0, 0, 0, 1},
    {"space", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 32, 1, 0, 0, 1, 1},
    {"unit separator",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     2,
     31,
     1,
     0,
     0,
     2,
     1},
    {"top byte", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 256, 1, 0, 0, 3, 1},
    {"above byte",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     2,
     257,
     1,
     0,
     0,
     4,
     1},
    {"delete", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 398, 1, 0, 0, 5, 1},
    {"backspace", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 8, 1, 0, 0, 6, 1},
    {"left", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 403, 1, 0, 1, 7, 0},
    {"left at start",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     0,
     403,
     1,
     1,
     0,
     7,
     1},
    {"right", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 405, 1, 1, 1, 8, 0},
    {"right at end",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     4,
     405,
     1,
     2,
     0,
     8,
     1},
    {"home", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 399, 1, 2, 1, 9, 1},
    {"home at start",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     0,
     399,
     1,
     3,
     0,
     10,
     2},
    {"end", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 400, 1, 3, 1, 12, 1},
    {"end at end",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     4,
     400,
     1,
     4,
     0,
     13,
     2},
    {"other", {edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}, 1u, 4, 2, 10, 1, 4, 0, 15, 1},
    {"toolkit left",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_note, 0},
     1u,
     4,
     2,
     402,
     1,
     4,
     0,
     16,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditBoxOnKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditBoxOnKeyChange edit_box_on_key_changes[] = {
    {edit_box_on_key_box, 129, 0x01},
    {edit_box_on_key_box, 129, 0x03},
    {edit_box_on_key_box, 129, 0x00},
    {edit_box_on_key_box, 129, 0x04},
};

enum EditBoxOnKeyCalled : uint8_t {
    edit_box_on_key_calls_insert_key,
    edit_box_on_key_calls_erase,
    edit_box_on_key_calls_beep,
    edit_box_on_key_calls_fallback
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditBoxOnKeyCall {
    EditBoxOnKeyCalled called{};
    uint8_t argument_count{};
    EditBoxOnKeyRef arguments[2]{};
    EditBoxOnKeyRef result{};
};

inline constexpr EditBoxOnKeyCall edit_box_on_key_calls[] = {
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 65}}, {-1, 0}},
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 32}}, {-1, 0}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 256}}, {-1, 0}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_erase, 2, {{edit_box_on_key_box, 0}, {-1, 1}}, {-1, 0}},
    {edit_box_on_key_calls_erase, 2, {{edit_box_on_key_box, 0}, {-1, 0}}, {-1, 0}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
    {edit_box_on_key_calls_fallback,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_note, 0}},
     {-1, 1}},
};
// End of reference cases twmyzpmxjh.

// Reference cases, generated: set xyvnshpjxt, 5 cases. Do not edit by hand.
enum ScrollDragBuffer : int8_t {
    scroll_drag_button,
    scroll_drag_note,
    scroll_drag_table,
    scroll_drag_owner
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScrollDragRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScrollDragCase {
    const char* name{};
    ScrollDragRef self{};
    ScrollDragRef event{};
    ScrollDragRef button_table{};
    ScrollDragRef button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t note_x{};
    int32_t note_y{};
    uint32_t note_buttons{};
    uint32_t table_contains{};
    uint32_t table_notify{};
    ScrollDragRef owner_table{};
    int32_t result{};
    /// Index into scroll_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scroll_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScrollDragCase scroll_drag_cases[] = {
    {"inside",
     {scroll_drag_button, 0},
     {scroll_drag_note, 0},
     {scroll_drag_table, 0},
     {scroll_drag_owner, 0},
     2,
     3,
     12,
     -7,
     1u,
     8900624u,
     10342672u,
     {scroll_drag_table, 0},
     1,
     0,
     1,
     0,
     3},
    {"outside",
     {scroll_drag_button, 0},
     {scroll_drag_note, 0},
     {scroll_drag_table, 0},
     {scroll_drag_owner, 0},
     1,
     3,
     12,
     -7,
     2u,
     8900624u,
     10342672u,
     {scroll_drag_table, 0},
     1,
     1,
     1,
     3,
     3},
    {"without parent",
     {scroll_drag_button, 0},
     {scroll_drag_note, 0},
     {scroll_drag_table, 0},
     {-1, 0},
     2,
     3,
     12,
     -7,
     16u,
     8900624u,
     10342672u,
     {scroll_drag_table, 0},
     1,
     2,
     1,
     6,
     2},
    {"miss after release",
     {scroll_drag_button, 0},
     {scroll_drag_note, 0},
     {scroll_drag_table, 0},
     {scroll_drag_owner, 0},
     0,
     3,
     12,
     -7,
     1u,
     8900624u,
     10342672u,
     {scroll_drag_table, 0},
     1,
     3,
     0,
     8,
     4},
    {"unrelated button",
     {scroll_drag_button, 0},
     {scroll_drag_note, 0},
     {scroll_drag_table, 0},
     {scroll_drag_owner, 0},
     1,
     3,
     12,
     -7,
     4u,
     8900624u,
     10342672u,
     {scroll_drag_table, 0},
     -1431699455,
     3,
     0,
     12,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScrollDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScrollDragChange scroll_drag_changes[] = {
    {scroll_drag_button, 60, 0x01},
    {scroll_drag_button, 60, 0x02},
    {scroll_drag_button, 60, 0x01},
};

enum ScrollDragCalled : uint8_t {
    scroll_drag_calls_captured,
    scroll_drag_calls_release,
    scroll_drag_calls_contains,
    scroll_drag_calls_notify
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScrollDragCall {
    ScrollDragCalled called{};
    uint8_t argument_count{};
    ScrollDragRef arguments[3]{};
    ScrollDragRef result{};
};

inline constexpr ScrollDragCall scroll_drag_calls[] = {
    {scroll_drag_calls_captured, 0, {}, {scroll_drag_button, 0}},
    {scroll_drag_calls_contains, 3, {{scroll_drag_button, 0}, {-1, 12}, {-1, 4294967289}}, {-1, 1}},
    {scroll_drag_calls_notify, 2, {{scroll_drag_owner, 0}, {-2, 0}}, {-1, 0}},
    {scroll_drag_calls_captured, 0, {}, {scroll_drag_button, 0}},
    {scroll_drag_calls_contains, 3, {{scroll_drag_button, 0}, {-1, 12}, {-1, 4294967289}}, {-1, 0}},
    {scroll_drag_calls_notify, 2, {{scroll_drag_owner, 0}, {-2, 0}}, {-1, 0}},
    {scroll_drag_calls_captured, 0, {}, {scroll_drag_button, 0}},
    {scroll_drag_calls_contains, 3, {{scroll_drag_button, 0}, {-1, 12}, {-1, 4294967289}}, {-1, 1}},
    {scroll_drag_calls_captured, 0, {}, {scroll_drag_button, 0}},
    {scroll_drag_calls_release, 0, {}, {-1, 0}},
    {scroll_drag_calls_captured, 0, {}, {-1, 0}},
    {scroll_drag_calls_contains, 3, {{scroll_drag_button, 0}, {-1, 12}, {-1, 4294967289}}, {-1, 0}},
};
// End of reference cases xyvnshpjxt.

// Reference cases, generated: set hgtjyzzkzr, 4 cases. Do not edit by hand.
enum EditParentBuffer : int8_t {
    edit_parent_box,
    edit_parent_note,
    edit_parent_owner,
    edit_parent_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditParentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditParentCase {
    const char* name{};
    EditParentRef self{};
    EditParentRef event{};
    EditParentRef box_parent{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t note_key{};
    EditParentRef owner_table{};
    uint32_t table_key{};
    uint32_t table_focus{};
    int32_t result{};
    /// Index into edit_parent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditParentCase edit_parent_cases[] = {
    {"parent accepts",
     {edit_parent_box, 0},
     {edit_parent_note, 0},
     {edit_parent_owner, 0},
     4,
     2,
     407,
     {edit_parent_table, 0},
     8900624u,
     10342672u,
     1,
     0,
     1},
    {"parent declines",
     {edit_parent_box, 0},
     {edit_parent_note, 0},
     {edit_parent_owner, 0},
     4,
     2,
     13,
     {edit_parent_table, 0},
     8900624u,
     10342672u,
     0,
     1,
     1},
    {"no parent",
     {edit_parent_box, 0},
     {edit_parent_note, 0},
     {-1, 0},
     4,
     2,
     407,
     {edit_parent_table, 0},
     8900624u,
     10342672u,
     939528448,
     2,
     0},
    {"shift tab",
     {edit_parent_box, 0},
     {edit_parent_note, 0},
     {edit_parent_owner, 0},
     4,
     2,
     9,
     {edit_parent_table, 0},
     8900624u,
     10342672u,
     1,
     2,
     3},
};

enum EditParentCalled : uint8_t {
    edit_parent_calls_key,
    edit_parent_calls_shift,
    edit_parent_calls_target,
    edit_parent_calls_focus
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditParentCall {
    EditParentCalled called{};
    uint8_t argument_count{};
    EditParentRef arguments[3]{};
    EditParentRef result{};
};

inline constexpr EditParentCall edit_parent_calls[] = {
    {edit_parent_calls_key, 2, {{edit_parent_owner, 0}, {edit_parent_note, 0}}, {-1, 1}},
    {edit_parent_calls_key, 2, {{edit_parent_owner, 0}, {edit_parent_note, 0}}, {-1, 0}},
    {edit_parent_calls_shift, 1, {{-1, 408}}, {-1, 1}},
    {edit_parent_calls_target,
     3,
     {{edit_parent_owner, 0}, {edit_parent_box, 0}, {edit_parent_note, 1}},
     {edit_parent_box, 0}},
    {edit_parent_calls_focus, 1, {{edit_parent_box, 0}}, {-1, 0}},
};
// End of reference cases hgtjyzzkzr.

// Reference cases, generated: set yynzmrpqvz, 1 case. Do not edit by hand.
enum EditTrimBuffer : int8_t { edit_trim_box, edit_trim_src, edit_trim_dst };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditTrimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditTrimCase {
    const char* name{};
    EditTrimRef self{};
    EditTrimRef source{};
    int32_t box_width{};
    EditTrimRef box_text{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t box_inset{};
    /// Index into edit_trim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_trim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditTrimCase edit_trim_cases[] = {
    {"empty still measured",
     {edit_trim_box, 0},
     {edit_trim_src, 0},
     10,
     {edit_trim_dst, 0},
     0,
     0,
     3,
     0,
     2,
     0,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditTrimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditTrimChange edit_trim_changes[] = {
    {edit_trim_box, 12, 0x0b},
    {edit_trim_dst, 0, 0x00},
};

enum EditTrimCalled : uint8_t { edit_trim_calls_measure, edit_trim_calls_erase };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditTrimCall {
    EditTrimCalled called{};
    uint8_t argument_count{};
    EditTrimRef arguments[4]{};
    EditTrimRef result{};
};

inline constexpr EditTrimCall edit_trim_calls[] = {
    {edit_trim_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {edit_trim_dst, 0}}, {-1, 0}},
    {edit_trim_calls_erase, 2, {{edit_trim_box, 0}, {-1, 0}}, {-1, 0}},
    {edit_trim_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {edit_trim_dst, 0}}, {-1, 0}},
};
// End of reference cases yynzmrpqvz.

namespace {
namespace gui = oa::kingdoms::ui::gui;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::KingdomsEditBox;
using gui::WindowMessage;

struct ExpRef {
    int8_t buffer = -1;
    int64_t offset = 0;
};

struct ExpCall {
    uint8_t called = 0;
    uint8_t argument_count = 0;
    ExpRef args[3]{};
    ExpRef result{};
};

struct GotArg {
    bool number = false;
    uint32_t bits = 0;
    void* pointer = nullptr;
};

struct GotCall {
    uint8_t called = 0;
    uint8_t count = 0;
    GotArg args[3]{};
};

struct Ids {
    int allocate = -1;
    int window_base = -1;
    int gadget_base = -1;
    int panel_base = -1;
    int focus_free = -1;
    int text_block = -1;
    int release_text = -1;
    int set_count = -1;
    int set_state = -1;
    int teardown = -1;
};

struct StoreBlock {
    uint32_t ref = 0;
    uint8_t* bytes = nullptr;
};

struct Driver {
    std::vector<ExpCall> expect;
    std::vector<GotCall> seen;
    std::vector<uint8_t*> owned;
    std::vector<uint8_t*> bases;
    std::vector<size_t> sizes;
    std::vector<StoreBlock> blocks;
    size_t cursor = 0;
    Ids id{};
    bool use_expect = true;
    int tail_calls = 0;
    uint32_t text_ref = 0;
    uint8_t* text_buf = nullptr;
};

Driver g_driver;
const char* g_case = "";

void release_maps() {
    for (uint8_t* pointer : g_driver.owned) {
        delete[] pointer;
    }
    g_driver.owned.clear();
    g_driver.bases.clear();
    g_driver.sizes.clear();
    g_driver.expect.clear();
    g_driver.seen.clear();
    g_driver.blocks.clear();
    g_driver.cursor = 0;
    g_driver.use_expect = true;
    g_driver.tail_calls = 0;
    g_driver.text_ref = 0;
    g_driver.text_buf = nullptr;
}

void begin_case(const char* name, const Ids& id) {
    release_maps();
    g_driver.id = id;
    g_case = name;
}

uint8_t* case_buffer(size_t size, int fill) {
    auto* pointer = new uint8_t[size];
    std::memset(pointer, fill, size);
    g_driver.owned.push_back(pointer);
    g_driver.bases.push_back(pointer);
    g_driver.sizes.push_back(size);
    return pointer;
}

void remember_block(uint32_t ref, uint8_t* bytes) {
    if (ref == 0 || bytes == nullptr) {
        return;
    }
    g_driver.blocks.push_back(StoreBlock{ref, bytes});
}

uint8_t* find_block(uint32_t ref) {
    for (const StoreBlock& item : g_driver.blocks) {
        if (item.ref == ref) {
            return item.bytes;
        }
    }
    return nullptr;
}

GotArg number_arg(uint32_t bits) {
    GotArg arg;
    arg.number = true;
    arg.bits = bits;
    return arg;
}

GotArg pointer_arg(void* pointer) {
    GotArg arg;
    arg.pointer = pointer;
    return arg;
}

ExpRef take(uint8_t called, const GotArg* args, uint8_t count) {
    GotCall got;
    got.called = called;
    got.count = count;
    for (uint8_t index = 0; index < count && index < 3; ++index) {
        got.args[index] = args[index];
    }
    ExpRef result;
    if (g_driver.cursor < g_driver.expect.size()) {
        result = g_driver.expect[g_driver.cursor].result;
    }
    g_driver.seen.push_back(got);
    ++g_driver.cursor;
    return result;
}

void* as_pointer(ExpRef result) {
    if (result.buffer < 0 || static_cast<size_t>(result.buffer) >= g_driver.bases.size()) {
        return nullptr;
    }
    return g_driver.bases[static_cast<size_t>(result.buffer)] + result.offset;
}

uint8_t id_of(int id) {
    return static_cast<uint8_t>(id);
}

void hook_window_base(void* context, oa::kingdoms::KingdomsWindow* self) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {pointer_arg(self)};
    take(id_of(g_driver.id.window_base), args, 1);
}

void hook_gadget_base(void* context, oa::kingdoms::KingdomsWindow* self) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {pointer_arg(self)};
    take(id_of(g_driver.id.gadget_base), args, 1);
}

void hook_panel_base(void* context, oa::kingdoms::KingdomsWindow* self) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {pointer_arg(self)};
    take(id_of(g_driver.id.panel_base), args, 1);
}

void hook_focus_free(void* context, oa::kingdoms::KingdomsSButton* self) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {pointer_arg(self)};
    take(id_of(g_driver.id.focus_free), args, 1);
}

oa_ref32 hook_allocate(void* context, uint32_t bytes) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {number_arg(bytes)};
    if (g_driver.id.allocate >= 0) {
        const auto result = take(id_of(g_driver.id.allocate), args, 1);
        if (result.buffer < 0) {
            return 0;
        }
        const oa_ref32 ref = 100;
        remember_block(ref, static_cast<uint8_t*>(as_pointer(result)));
        return ref;
    }
    OA_CHECK(bytes == 128);
    if (!g_driver.use_expect) {
        remember_block(g_driver.text_ref, g_driver.text_buf);
        return g_driver.text_ref;
    }
    const ExpRef result = take(id_of(g_driver.id.text_block), args, 1);
    if (result.buffer < 0) {
        return 0;
    }
    auto* buffer = static_cast<uint8_t*>(as_pointer(result));
    remember_block(g_driver.text_ref, buffer);
    return g_driver.text_ref;
}

uint8_t* hook_bytes(void* context, oa_ref32 block) {
    OA_CHECK(context == &g_driver);
    OA_CHECK(block != 0);
    return find_block(block);
}

void hook_release(void* context, oa_ref32 text) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {pointer_arg(find_block(text))};
    take(id_of(g_driver.id.release_text), args, 1);
}

void check_edit_setup(KingdomsWindow* window) {
    if (g_driver.id.text_block >= 0) {
        const auto* edit = reinterpret_cast<const KingdomsEditBox*>(window);
        OA_CHECK(edit->limit_index == 0);
        OA_CHECK(edit->moving_index == 0);
        OA_CHECK(edit->pixel_measure == 0);
        OA_CHECK(edit->inset == 0);
    }
}

void hook_set_count(void* context, oa::kingdoms::KingdomsWindow* self, int32_t count) {
    OA_CHECK(context == &g_driver);
    check_edit_setup(self);
    const GotArg args[] = {pointer_arg(self), number_arg(static_cast<uint32_t>(count))};
    take(id_of(g_driver.id.set_count), args, 2);
}

void hook_set_state(void* context, oa::kingdoms::KingdomsWindow* self, int32_t state) {
    OA_CHECK(context == &g_driver);
    check_edit_setup(self);
    const GotArg args[] = {pointer_arg(self), number_arg(static_cast<uint32_t>(state))};
    take(id_of(g_driver.id.set_state), args, 2);
}

void hook_teardown(void* context, oa::kingdoms::KingdomsWindow* self) {
    OA_CHECK(context == &g_driver);
    const GotArg args[] = {pointer_arg(self)};
    take(id_of(g_driver.id.teardown), args, 1);
}

void hook_focus_load(void* context, oa::kingdoms::KingdomsSButton*, std::istream&) {
    OA_CHECK(context == &g_driver);
    ++g_driver.tail_calls;
}

void hook_focus_write(void* context, oa::kingdoms::KingdomsSButton*, std::ostream&) {
    OA_CHECK(context == &g_driver);
    ++g_driver.tail_calls;
}

void hook_gadget_load(void* context, oa::kingdoms::KingdomsWindow*, std::istream&) {
    OA_CHECK(context == &g_driver);
    ++g_driver.tail_calls;
}

void hook_gadget_check(void* context, oa::kingdoms::KingdomsWindow*, std::ostream&) {
    OA_CHECK(context == &g_driver);
    ++g_driver.tail_calls;
}

gui::WidgetConstructionHooks construction() {
    gui::WidgetConstructionHooks hooks{};
    hooks.context = &g_driver;
    hooks.records.context = &g_driver;
    hooks.records.allocate = hook_allocate;
    hooks.records.bytes = hook_bytes;
    hooks.records.release = hook_release;
    hooks.window_base = hook_window_base;
    hooks.gadget_base = hook_gadget_base;
    hooks.panel_base = hook_panel_base;
    hooks.focus_free_base = hook_focus_free;
    hooks.set_count = hook_set_count;
    hooks.set_state = hook_set_state;
    hooks.gadget_teardown = hook_teardown;
    hooks.focus_free_load = hook_focus_load;
    hooks.focus_free_write = hook_focus_write;
    hooks.gadget_load = hook_gadget_load;
    hooks.gadget_check = hook_gadget_check;
    return hooks;
}

template <typename Call>
void load_expect(const Call* calls, uint32_t first, uint32_t count) {
    for (uint32_t index = 0; index < count; ++index) {
        const auto& call = calls[first + index];
        ExpCall exp;
        exp.called = static_cast<uint8_t>(call.called);
        exp.argument_count = call.argument_count;
        for (uint8_t arg = 0; arg < call.argument_count && arg < 3; ++arg) {
            exp.args[arg].buffer = call.arguments[arg].buffer;
            exp.args[arg].offset = call.arguments[arg].offset;
        }
        exp.result.buffer = call.result.buffer;
        exp.result.offset = call.result.offset;
        g_driver.expect.push_back(exp);
    }
}

bool in_base(void* pointer, int8_t& buffer, int64_t& offset) {
    if (pointer == nullptr) {
        return false;
    }
    auto* address = static_cast<uint8_t*>(pointer);
    for (size_t index = 0; index < g_driver.bases.size(); ++index) {
        uint8_t* base = g_driver.bases[index];
        uint8_t* end = base + g_driver.sizes[index];
        if (!std::less<uint8_t*>{}(address, base) && std::less<uint8_t*>{}(address, end)) {
            buffer = static_cast<int8_t>(index);
            offset = address - base;
            return true;
        }
    }
    return false;
}

void check_arg(const ExpRef& expected, const GotArg& got) {
    if (got.number) {
        OA_CHECK(expected.buffer == -1);
        OA_CHECK(got.bits == static_cast<uint32_t>(expected.offset));
        return;
    }
    if (got.pointer == nullptr) {
        OA_CHECK(expected.buffer < 0);
        OA_CHECK(expected.offset == 0);
        return;
    }
    int8_t buffer = -1;
    int64_t offset = 0;
    if (in_base(got.pointer, buffer, offset)) {
        OA_CHECK(expected.buffer == buffer);
        OA_CHECK(expected.offset == offset);
        return;
    }
    OA_CHECK(expected.buffer == -2);
    OA_CHECK(expected.offset == 0);
}

void check_calls() {
    if (g_driver.seen.size() != g_driver.expect.size()) {
        std::fprintf(
            stderr,
            "%s: %zu calls, expected %zu\n",
            g_case,
            g_driver.seen.size(),
            g_driver.expect.size()
        );
    }
    OA_CHECK(g_driver.seen.size() == g_driver.expect.size());
    const size_t count = std::min(g_driver.seen.size(), g_driver.expect.size());
    for (size_t index = 0; index < count; ++index) {
        OA_CHECK(g_driver.seen[index].called == g_driver.expect[index].called);
        OA_CHECK(g_driver.seen[index].count == g_driver.expect[index].argument_count);
        const uint8_t args =
            std::min(g_driver.seen[index].count, g_driver.expect[index].argument_count);
        for (uint8_t arg = 0; arg < args; ++arg) {
            check_arg(g_driver.expect[index].args[arg], g_driver.seen[index].args[arg]);
        }
        const ExpRef& result = g_driver.expect[index].result;
        if (result.buffer >= 0) {
            OA_CHECK(result.offset >= 0);
        } else {
            OA_CHECK(result.buffer == -1);
        }
    }
}

template <typename Change>
void check_memory(
    int8_t index,
    const std::vector<uint8_t>& initial,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    const uint8_t* buf = g_driver.bases[static_cast<size_t>(index)];
    const size_t size = g_driver.sizes[static_cast<size_t>(index)];
    std::vector<char> listed(size, 0);
    for (uint32_t change_index = 0; change_index < count; ++change_index) {
        const auto& change = changes[first + change_index];
        if (change.buffer != index) {
            continue;
        }
        OA_CHECK(change.offset < size);
        if (change.offset >= size) {
            continue;
        }
        const bool ok = buf[change.offset] == change.value;
        if (!ok) {
            std::fprintf(
                stderr,
                "%s buffer %d offset %u got %02x want %02x\n",
                g_case,
                int(index),
                change.offset,
                buf[change.offset],
                change.value
            );
        }
        OA_CHECK(ok);
        listed[change.offset] = 1;
    }
    for (size_t byte = 0; byte < size; ++byte) {
        if (!listed[byte] && buf[byte] != initial[byte]) {
            std::fprintf(
                stderr,
                "%s buffer %d untouched %zu got %02x want %02x\n",
                g_case,
                int(index),
                byte,
                buf[byte],
                initial[byte]
            );
        }
        if (!listed[byte]) {
            OA_CHECK(buf[byte] == initial[byte]);
        }
    }
}

void check_same(int8_t index, const std::vector<uint8_t>& initial) {
    const uint8_t* buf = g_driver.bases[static_cast<size_t>(index)];
    for (size_t byte = 0; byte < initial.size(); ++byte) {
        if (buf[byte] != initial[byte]) {
            std::fprintf(
                stderr,
                "%s buffer %d untouched %zu got %02x want %02x\n",
                g_case,
                int(index),
                byte,
                buf[byte],
                initial[byte]
            );
        }
        OA_CHECK(buf[byte] == initial[byte]);
    }
}

std::vector<uint8_t> snapshot(int8_t index) {
    const uint8_t* buf = g_driver.bases[static_cast<size_t>(index)];
    return std::vector<uint8_t>(buf, buf + g_driver.sizes[static_cast<size_t>(index)]);
}

template <typename Change>
uint32_t calls_word(int8_t buffer, const Change* changes, uint32_t first, uint32_t count) {
    uint8_t bytes[4] = {};
    bool any = false;
    for (uint32_t index = 0; index < count; ++index) {
        const auto& change = changes[first + index];
        if (change.buffer == buffer && change.offset < 4) {
            bytes[change.offset] = change.value;
            any = true;
        }
    }
    if (!any) {
        return 0;
    }
    return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 | uint32_t(bytes[2]) << 16 |
           uint32_t(bytes[3]) << 24;
}

template <typename Change>
uint32_t
word_at(int8_t buffer, const Change* changes, uint32_t first, uint32_t count, uint32_t offset) {
    uint8_t bytes[4] = {};
    for (uint32_t index = 0; index < count; ++index) {
        const auto& change = changes[first + index];
        if (change.buffer != buffer) {
            continue;
        }
        if (change.offset >= offset && change.offset < offset + 4) {
            bytes[change.offset - offset] = change.value;
        }
    }
    return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 | uint32_t(bytes[2]) << 16 |
           uint32_t(bytes[3]) << 24;
}

void check_pointer_result(void* got, int8_t buffer, int64_t offset) {
    if (buffer < 0) {
        OA_CHECK(got == nullptr);
        return;
    }
    OA_CHECK(got == g_driver.bases[static_cast<size_t>(buffer)] + offset);
}

// A write succeeds and the position cannot be read, so only the caller's
// rejected-position check sets badbit.
class PositionBuf : public std::stringbuf {
  protected:

    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
};

template <typename Call>
std::string text_from_calls(
    const Call* calls,
    uint32_t first,
    uint32_t count,
    int number_id,
    int space_id,
    int byte_id,
    int length_id,
    int text_id,
    const char* text
) {
    std::string out;
    for (uint32_t index = 0; index < count; ++index) {
        const auto& call = calls[first + index];
        const int kind = static_cast<int>(call.called);
        if (kind == number_id) {
            const auto bits = static_cast<uint32_t>(call.arguments[1].offset);
            out += std::to_string(static_cast<int32_t>(bits));
        } else if (kind == length_id) {
            const auto bits = static_cast<uint32_t>(call.arguments[1].offset);
            out += std::to_string(bits);
        } else if (kind == space_id || kind == byte_id) {
            out.push_back(static_cast<char>(static_cast<uint32_t>(call.arguments[1].offset)));
        } else if (kind == text_id && text != nullptr) {
            out += text;
        }
    }
    return out;
}

template <typename Call>
bool position_rejected(const Call* calls, uint32_t first, uint32_t count, int position_id) {
    for (uint32_t index = 0; index < count; ++index) {
        const auto& call = calls[first + index];
        if (static_cast<int>(call.called) != position_id) {
            continue;
        }
        if (static_cast<uint32_t>(call.result.offset) == 0xffffffffu) {
            return true;
        }
    }
    return false;
}

void check_window_create() {
    Ids id;
    id.allocate = window_create_calls_allocate;
    id.window_base = window_create_calls_base;
    for (const WindowCreateCase& item : window_create_cases) {
        begin_case(item.name, id);
        case_buffer(121, 0xa5);
        load_expect(window_create_calls, item.first_call, item.call_count);
        const uint32_t calls = calls_word(
            window_create_storage, window_create_changes, item.first_change, item.change_count
        );
        const auto initial = snapshot(window_create_storage);
        auto* got = oa::kingdoms::ui::gui::window_create(item.ecx, calls, construction());
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            window_create_storage,
            initial,
            window_create_changes,
            item.first_change,
            item.change_count
        );
    }
}

void check_single_create() {
    Ids id;
    id.allocate = single_create_calls_allocate;
    id.gadget_base = single_create_calls_gadget;
    for (const SingleCreateCase& item : single_create_cases) {
        begin_case(item.name, id);
        case_buffer(198, 0xa5);
        load_expect(single_create_calls, item.first_call, item.call_count);
        const uint32_t calls = calls_word(
            single_create_storage, single_create_changes, item.first_change, item.change_count
        );
        const auto initial = snapshot(single_create_storage);
        auto* got = oa::kingdoms::ui::gui::single_edit_create(item.ecx, calls, construction());
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            single_create_storage,
            initial,
            single_create_changes,
            item.first_change,
            item.change_count
        );
    }
}

void check_grid_create() {
    Ids id;
    id.allocate = grid_create_calls_allocate;
    id.gadget_base = grid_create_calls_gadget;
    for (const GridCreateCase& item : grid_create_cases) {
        begin_case(item.name, id);
        case_buffer(173, 0xa5);
        load_expect(grid_create_calls, item.first_call, item.call_count);
        const uint32_t calls = calls_word(
            grid_create_storage, grid_create_changes, item.first_change, item.change_count
        );
        const auto initial = snapshot(grid_create_storage);
        auto* got = oa::kingdoms::ui::gui::grid_box_create(item.ecx, calls, construction());
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            grid_create_storage, initial, grid_create_changes, item.first_change, item.change_count
        );
    }
}

void check_page_create() {
    Ids id;
    id.allocate = page_create_calls_allocate;
    id.panel_base = page_create_calls_panel;
    for (const PageCreateCase& item : page_create_cases) {
        begin_case(item.name, id);
        case_buffer(141, 0xa5);
        load_expect(page_create_calls, item.first_call, item.call_count);
        const uint32_t calls = calls_word(
            page_create_storage, page_create_changes, item.first_change, item.change_count
        );
        const auto initial = snapshot(page_create_storage);
        auto* got = oa::kingdoms::ui::gui::page_control_create(item.ecx, calls, construction());
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            page_create_storage, initial, page_create_changes, item.first_change, item.change_count
        );
    }
}

void check_sbutton_construct() {
    Ids id;
    id.focus_free = sbutton_construct_calls_focus_free;
    for (const SbuttonConstructCase& item : sbutton_construct_cases) {
        begin_case(item.name, id);
        auto* storage = case_buffer(121, 0xa5);
        load_expect(sbutton_construct_calls, item.first_call, item.call_count);
        const uint32_t calls = calls_word(
            sbutton_construct_storage,
            sbutton_construct_changes,
            item.first_change,
            item.change_count
        );
        const auto initial = snapshot(sbutton_construct_storage);
        auto* got = oa::kingdoms::ui::gui::sbutton_construct(
            reinterpret_cast<oa::kingdoms::KingdomsSButton*>(storage), calls, construction()
        );
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            sbutton_construct_storage,
            initial,
            sbutton_construct_changes,
            item.first_change,
            item.change_count
        );
    }
}

void check_stage_construct() {
    Ids id;
    id.gadget_base = stage_construct_calls_gadget;
    id.set_count = stage_construct_calls_set_count;
    id.set_state = stage_construct_calls_set_state;
    for (const StageConstructCase& item : stage_construct_cases) {
        begin_case(item.name, id);
        auto* storage = case_buffer(129, 0xa5);
        load_expect(stage_construct_calls, item.first_call, item.call_count);
        const uint32_t calls = calls_word(
            stage_construct_storage, stage_construct_changes, item.first_change, item.change_count
        );
        const auto initial = snapshot(stage_construct_storage);
        auto* got = oa::kingdoms::ui::gui::stage_button_construct(
            reinterpret_cast<oa::kingdoms::KingdomsStageButton*>(storage), calls, construction()
        );
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            stage_construct_storage,
            initial,
            stage_construct_changes,
            item.first_change,
            item.change_count
        );
    }
}

void check_edit_construct() {
    Ids id;
    id.gadget_base = edit_construct_calls_gadget;
    id.text_block = edit_construct_calls_text_block;
    id.set_count = edit_construct_calls_set_count;
    id.set_state = edit_construct_calls_set_state;
    for (const EditConstructCase& item : edit_construct_cases) {
        begin_case(item.name, id);
        auto* storage = case_buffer(141, 0xa5);
        case_buffer(128, 0x5a);
        load_expect(edit_construct_calls, item.first_call, item.call_count);
        g_driver.text_ref = word_at(
            edit_construct_storage,
            edit_construct_changes,
            item.first_change,
            item.change_count,
            121
        );
        const uint32_t calls = calls_word(
            edit_construct_storage, edit_construct_changes, item.first_change, item.change_count
        );
        const auto stored = snapshot(edit_construct_storage);
        const auto text = snapshot(edit_construct_text);
        auto* got = oa::kingdoms::ui::gui::edit_box_construct(
            reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(storage), calls, construction()
        );
        check_pointer_result(got, item.result.buffer, item.result.offset);
        check_calls();
        check_memory(
            edit_construct_storage,
            stored,
            edit_construct_changes,
            item.first_change,
            item.change_count
        );
        check_memory(
            edit_construct_text, text, edit_construct_changes, item.first_change, item.change_count
        );
    }
}

void check_edit_destroy() {
    Ids id;
    id.release_text = edit_destroy_calls_release;
    id.teardown = edit_destroy_calls_gadget;
    for (const EditDestroyCase& item : edit_destroy_cases) {
        begin_case(item.name, id);
        auto* storage = case_buffer(141, 0xa5);
        case_buffer(4, 0);
        load_expect(edit_destroy_calls, item.first_call, item.call_count);
        auto* box = reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(storage);
        if (item.storage_text.buffer >= 0) {
            constexpr uint32_t ref = 0x38001100;
            box->text = ref;
            remember_block(ref, g_driver.bases[static_cast<size_t>(item.storage_text.buffer)]);
        } else {
            box->text = 0;
        }
        const uint32_t calls = calls_word(
            edit_destroy_storage, edit_destroy_changes, item.first_change, item.change_count
        );
        const auto stored = snapshot(edit_destroy_storage);
        const auto text = snapshot(edit_destroy_text);
        oa::kingdoms::ui::gui::edit_box_destroy(box, calls, construction());
        check_calls();
        check_memory(
            edit_destroy_storage, stored, edit_destroy_changes, item.first_change, item.change_count
        );
        check_memory(
            edit_destroy_text, text, edit_destroy_changes, item.first_change, item.change_count
        );
    }
}

void check_sbutton_load() {
    Ids id;
    for (const SbuttonLoadCase& item : sbutton_load_cases) {
        begin_case(item.name, id);
        g_driver.use_expect = false;
        auto* button = case_buffer(4, 0xa5);
        case_buffer(4, 0);
        const auto stored = snapshot(sbutton_load_button);
        const auto source = snapshot(sbutton_load_stream);
        std::istringstream stream("0 ");
        auto* got = oa::kingdoms::ui::gui::sbutton_load_from_stream(
            reinterpret_cast<oa::kingdoms::KingdomsSButton*>(button), stream, construction()
        );
        check_pointer_result(got, item.result.buffer, item.result.offset);
        OA_CHECK(g_driver.tail_calls == 1);
        check_same(sbutton_load_button, stored);
        check_same(sbutton_load_stream, source);
    }
}

void check_stage_load() {
    Ids id;
    for (const StageLoadCase& item : stage_load_cases) {
        begin_case(item.name, id);
        g_driver.use_expect = false;
        auto* button = case_buffer(129, 0xa5);
        case_buffer(4, 0);
        const int32_t value = static_cast<int32_t>(word_at(
            stage_load_button, stage_load_changes, item.first_change, item.change_count, 121
        ));
        const auto stored = snapshot(stage_load_button);
        const auto source = snapshot(stage_load_stream);
        std::ostringstream body;
        body << value << ' ' << value << ' ' << value;
        std::istringstream stream(body.str());
        auto* got = oa::kingdoms::ui::gui::stage_button_load_state(
            reinterpret_cast<oa::kingdoms::KingdomsStageButton*>(button), stream, construction()
        );
        check_pointer_result(got, item.result.buffer, item.result.offset);
        OA_CHECK(g_driver.tail_calls == 1);
        check_memory(
            stage_load_button, stored, stage_load_changes, item.first_change, item.change_count
        );
        check_same(stage_load_stream, source);
    }
}

void check_edit_load() {
    Ids id;
    for (const EditLoadCase& item : edit_load_cases) {
        begin_case(item.name, id);
        g_driver.use_expect = false;
        auto* box = case_buffer(141, 0xa5);
        auto* text = case_buffer(128, 0xa5);
        case_buffer(16, 0);
        g_driver.text_ref =
            word_at(edit_load_box, edit_load_changes, item.first_change, item.change_count, 121);
        g_driver.text_buf = text;
        const int32_t count = static_cast<int32_t>(
            word_at(edit_load_box, edit_load_changes, item.first_change, item.change_count, 125)
        );
        const auto stored = snapshot(edit_load_box);
        const auto letters = snapshot(edit_load_text);
        const auto source = snapshot(edit_load_stream);
        std::string body;
        body += std::to_string(count);
        body += ' ';
        body += std::to_string(count);
        body += ' ';
        body.append(static_cast<size_t>(count), static_cast<char>(0xa5));
        body += ' ';
        body += std::to_string(count);
        body += ' ';
        body += std::to_string(count);
        body += ' ';
        body += std::to_string(count);
        body += ' ';
        body += std::to_string(count);
        std::istringstream stream(body);
        auto* got = oa::kingdoms::ui::gui::edit_box_load_from_stream(
            reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(box), stream, construction()
        );
        check_pointer_result(got, item.result.buffer, item.result.offset);
        OA_CHECK(g_driver.tail_calls == 1);
        check_memory(
            edit_load_box, stored, edit_load_changes, item.first_change, item.change_count
        );
        check_memory(
            edit_load_text, letters, edit_load_changes, item.first_change, item.change_count
        );
        check_same(edit_load_stream, source);
    }
}

const char* label_for(const char* name) {
    if (std::strcmp(name, "null label") == 0) {
        return nullptr;
    }
    if (std::strcmp(name, "empty count") == 0 || std::strcmp(name, "disabled") == 0) {
        return "Disabled";
    }
    if (std::strcmp(name, "enabled") == 0 || std::strcmp(name, "enabled hidden by count") == 0) {
        return "Enabled";
    }
    if (std::strcmp(name, "other") == 0) {
        return "Other";
    }
    if (std::strcmp(name, "empty text") == 0) {
        return "";
    }
    if (std::strcmp(name, "prefix") == 0) {
        return "Dis";
    }
    if (std::strcmp(name, "second byte differs") == 0) {
        return "DXisabled";
    }
    if (std::strcmp(name, "longer") == 0) {
        return "DisabledX";
    }
    if (std::strcmp(name, "first byte differs") == 0) {
        return "Xisabled";
    }
    return nullptr;
}

void check_state_index() {
    Ids id;
    for (const StateIndexCase& item : state_index_cases) {
        begin_case(item.name, id);
        auto* box = case_buffer(128, 0xa5);
        auto* text = case_buffer(16, 0);
        const char* letters = label_for(item.name);
        const bool known = std::strcmp(item.name, "null label") == 0 || letters != nullptr;
        OA_CHECK(known);
        const char* label = nullptr;
        if (letters != nullptr) {
            std::memcpy(text, letters, std::strlen(letters) + 1);
            label = reinterpret_cast<const char*>(text);
        }
        auto* edit = reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(box);
        edit->window.state_count = item.box_state_count;
        const auto stored = snapshot(state_index_box);
        const int32_t got = oa::kingdoms::ui::gui::edit_box_state_index_for_name(edit, label);
        OA_CHECK(got == item.result);
        check_same(state_index_box, stored);
    }
    {
        begin_case("past the two names", {});
        auto* box = case_buffer(128, 0xa5);
        auto* text = case_buffer(16, 0);
        std::memcpy(text, "Beyond", 7);
        auto* edit = reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(box);
        edit->window.state_count = 3;
        const int32_t got = oa::kingdoms::ui::gui::edit_box_state_index_for_name(
            edit, reinterpret_cast<const char*>(text)
        );
        OA_CHECK(got == -1);
    }
}

void check_state_name() {
    OA_CHECK(std::strcmp(state_name_cases[2].name, "zero") == 0);
    OA_CHECK(std::strcmp(state_name_cases[3].name, "one") == 0);
    Ids id;
    for (const StateNameCase& item : state_name_cases) {
        begin_case(item.name, id);
        auto* box = case_buffer(128, 0xa5);
        auto* edit = reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(box);
        edit->window.state_count = item.box_state_count;
        const auto stored = snapshot(state_name_box);
        const char* got = oa::kingdoms::ui::gui::edit_box_state_name(edit, item.index);
        if (item.result == 0) {
            OA_CHECK(got == nullptr);
        } else if (item.result == state_name_cases[2].result) {
            OA_CHECK(got != nullptr && std::strcmp(got, "Disabled") == 0);
        } else if (item.result == state_name_cases[3].result) {
            OA_CHECK(got != nullptr && std::strcmp(got, "Enabled") == 0);
        } else {
            OA_CHECK(false);
        }
        check_same(state_name_box, stored);
    }
    {
        begin_case("past the two names", {});
        auto* box = case_buffer(128, 0xa5);
        auto* edit = reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(box);
        edit->window.state_count = 3;
        OA_CHECK(oa::kingdoms::ui::gui::edit_box_state_name(edit, 2) == nullptr);
    }
}

void check_sbutton_write() {
    Ids id;
    for (const SbuttonWriteCase& item : sbutton_write_cases) {
        begin_case(item.name, id);
        g_driver.use_expect = false;
        auto* button = case_buffer(4, 0);
        const auto buttons = snapshot(sbutton_write_button);
        const bool failed = position_rejected(
            sbutton_write_calls, item.first_call, item.call_count, sbutton_write_calls_position
        );
        auto* self = reinterpret_cast<oa::kingdoms::KingdomsSButton*>(button);
        if (failed) {
            PositionBuf buffer;
            std::ostream stream(&buffer);
            oa::kingdoms::ui::gui::sbutton_write_to_stream(self, stream, construction());
            OA_CHECK((stream.rdstate() & std::ios::badbit) != 0);
        } else {
            std::ostringstream stream;
            oa::kingdoms::ui::gui::sbutton_write_to_stream(self, stream, construction());
            const std::string want = text_from_calls(
                sbutton_write_calls,
                item.first_call,
                item.call_count,
                sbutton_write_calls_number,
                sbutton_write_calls_space,
                sbutton_write_calls_byte,
                -1,
                -1,
                nullptr
            );
            OA_CHECK(stream.str() == want);
            OA_CHECK((stream.rdstate() & std::ios::badbit) == 0);
        }
        OA_CHECK(g_driver.tail_calls == 1);
        check_same(sbutton_write_button, buttons);
    }
}

void check_stage_save() {
    Ids id;
    for (const StageSaveCase& item : stage_save_cases) {
        begin_case(item.name, id);
        g_driver.use_expect = false;
        auto* button = case_buffer(129, 0xa5);
        auto* stage = reinterpret_cast<oa::kingdoms::KingdomsStageButton*>(button);
        stage->latched_state = item.button_latched_state;
        stage->latched_text = item.button_latched_text;
        const auto buttons = snapshot(stage_save_button);
        const bool failed = position_rejected(
            stage_save_calls, item.first_call, item.call_count, stage_save_calls_position
        );
        if (failed) {
            PositionBuf buffer;
            std::ostream stream(&buffer);
            oa::kingdoms::ui::gui::stage_button_save_state(stage, stream, construction());
            OA_CHECK((stream.rdstate() & std::ios::badbit) != 0);
        } else {
            std::ostringstream stream;
            oa::kingdoms::ui::gui::stage_button_save_state(stage, stream, construction());
            const std::string want = text_from_calls(
                stage_save_calls,
                item.first_call,
                item.call_count,
                stage_save_calls_number,
                stage_save_calls_space,
                stage_save_calls_byte,
                -1,
                -1,
                nullptr
            );
            OA_CHECK(stream.str() == want);
            OA_CHECK((stream.rdstate() & std::ios::badbit) == 0);
        }
        OA_CHECK(g_driver.tail_calls == 1);
        check_same(stage_save_button, buttons);
    }
}

void check_edit_write() {
    Ids id;
    for (const EditWriteCase& item : edit_write_cases) {
        begin_case(item.name, id);
        g_driver.use_expect = false;
        auto* storage = case_buffer(141, 0xa5);
        auto* text = case_buffer(16, 0);
        auto* box = reinterpret_cast<oa::kingdoms::KingdomsEditBox*>(storage);
        constexpr uint32_t ref = 1;
        box->text = ref;
        remember_block(ref, text);
        box->limit_index = item.box_limit_index;
        box->moving_index = item.box_moving_index;
        box->pixel_measure = item.box_pixel_measure;
        box->inset = item.box_inset;
        const char* letters = "";
        if (std::strcmp(item.name, "two characters") == 0) {
            text[0] = 'A';
            text[1] = 'b';
            text[2] = 0;
            letters = "Ab";
        } else {
            OA_CHECK(std::strcmp(item.name, "empty") == 0);
            text[0] = 0;
        }
        const auto stored = snapshot(edit_write_box);
        const auto text_bytes = snapshot(edit_write_text);
        const bool failed = position_rejected(
            edit_write_calls, item.first_call, item.call_count, edit_write_calls_position
        );
        const std::string want = text_from_calls(
            edit_write_calls,
            item.first_call,
            item.call_count,
            edit_write_calls_number,
            edit_write_calls_space,
            edit_write_calls_byte,
            edit_write_calls_length,
            edit_write_calls_text,
            letters
        );
        if (failed) {
            PositionBuf buffer;
            std::ostream stream(&buffer);
            oa::kingdoms::ui::gui::edit_box_write_to_stream(box, stream, construction());
            OA_CHECK(buffer.str() == want);
            OA_CHECK((stream.rdstate() & std::ios::badbit) != 0);
        } else {
            std::ostringstream stream;
            oa::kingdoms::ui::gui::edit_box_write_to_stream(box, stream, construction());
            OA_CHECK(stream.str() == want);
            OA_CHECK((stream.rdstate() & std::ios::badbit) == 0);
        }
        OA_CHECK(g_driver.tail_calls == 1);
        check_same(edit_write_box, stored);
        check_same(edit_write_text, text_bytes);
    }
}

const char* dock_label(const char* name) {
    if (std::strcmp(name, "match") == 0) {
        return "DockBar";
    }
    if (std::strcmp(name, "other") == 0) {
        return "Other";
    }
    if (std::strcmp(name, "empty") == 0) {
        return "";
    }
    return nullptr;
}

bool low_byte(int64_t result) {
    return (result & 0xff) != 0;
}

// Each case owns one control, its parent, the message and the desktop.
// A drag reports the message reference as the value of the notice.
struct Screen {
    static constexpr oa_ref32 parent_id = 1;
    static constexpr oa_ref32 control_id = 2;
    static constexpr oa_ref32 desktop_id = 3;
    static constexpr oa_ref32 message_id = 4;
    static constexpr oa_ref32 text_id = 5;

    KingdomsEditBox parent{};
    oa::kingdoms::KingdomsUiBlock desktop{};
    WindowMessage message{};
    uint8_t* control{};
    uint8_t* text{};
    gui::ToolkitHooks hooks{};
    int desktop_lookups{};
    int moves{};
    int notices{};
    int handles{};
    uint32_t next{};
    int32_t code{};
    bool answer{};
    const WindowMessage* expected_message{};
    const ScrollDragCall* drag{};
    const EditBoxOnKeyCall* key{};
    const EditParentCall* parent_call{};
    int measures{};
    int deletes{};
    bool trim{};

    explicit Screen(uint8_t* bytes = nullptr) : control(bytes) {
        hooks.context = this;
        hooks.handle = handle;
        hooks.notify = notify;
        hooks.contains = contains;
        hooks.text_width = measure;
        hooks.box_delete_character = erase;
        hooks.box_insert_key = insert;
        hooks.beep = beep;
        hooks.key_is_down = shift;
        hooks.focus_target = target;
        hooks.dispatch = dispatch;
    }

    static Screen& screen(void* context) { return *static_cast<Screen*>(context); }

    gui::ToolkitAccess access() {
        gui::ToolkitStore store{};
        store.context = this;
        store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& s = screen(context);
            switch (ref) {
            case control_id:
                return s.control;
            case parent_id:
                return reinterpret_cast<uint8_t*>(&s.parent);
            case desktop_id:
                ++s.desktop_lookups;
                return reinterpret_cast<uint8_t*>(&s.desktop);
            case text_id:
                return s.text;
            case message_id:
                return reinterpret_cast<uint8_t*>(&s.message);
            default:
                OA_CHECK(false);
                return nullptr;
            }
        };
        store.reference_of = [](void* context, const void* ptr) -> oa_ref32 {
            auto& s = screen(context);
            if (ptr == &s.parent)
                return parent_id;
            if (ptr == &s.message)
                return message_id;
            OA_CHECK(ptr == s.control);
            return control_id;
        };
        return gui::ToolkitAccess(store, hooks, desktop_id);
    }

    static bool handle(void* context, oa_ref32 ref, int32_t slot, const WindowMessage* event) {
        auto& s = screen(context);
        ++s.handles;
        OA_CHECK(slot == s.code);
        OA_CHECK(event == s.expected_message);
        OA_CHECK(ref == (slot == 6 ? parent_id : control_id));
        if (slot == 6) {
            if (s.key) {
                const auto& call = s.key[s.next++];
                OA_CHECK(call.called == edit_box_on_key_calls_fallback);
                OA_CHECK(call.arguments[1].buffer == edit_box_on_key_note);
                return low_byte(call.result.offset);
            }
            const auto& call = s.parent_call[s.next++];
            OA_CHECK(call.called == edit_parent_calls_key);
            OA_CHECK(call.arguments[0].buffer == edit_parent_owner);
            OA_CHECK(call.arguments[1].buffer == edit_parent_note);
            return low_byte(call.result.offset);
        }
        if (slot == 512) {
            ++s.moves;
            OA_CHECK(s.desktop.leading[5] == 0);
            if (s.drag) {
                gui::WindowHooks window{};
                window.context = context;
                window.captured = [](void* c) -> const KingdomsWindow* {
                    auto& state = screen(c);
                    const auto& call = state.drag[state.next++];
                    OA_CHECK(call.called == scroll_drag_calls_captured);
                    OA_CHECK(call.result.offset == 0);
                    return state.access().captured();
                };
                window.hit = [](void* c, KingdomsWindow& w, int32_t x, int32_t y) -> uint8_t {
                    OA_CHECK(&w == reinterpret_cast<KingdomsWindow*>(screen(c).control));
                    return contains(c, control_id, x, y);
                };
                return gui::gui_is_hit_or_manager(
                    *reinterpret_cast<KingdomsWindow*>(s.control), event, window
                );
            }
        }
        return s.answer;
    }

    static bool contains(void* context, oa_ref32 ref, int32_t x, int32_t y) {
        auto& s = screen(context);
        OA_CHECK(ref == control_id);
        const auto& call = s.drag[s.next++];
        OA_CHECK(call.called == scroll_drag_calls_contains);
        OA_CHECK(call.arguments[0].buffer == scroll_drag_button);
        OA_CHECK(x == call.arguments[1].offset);
        OA_CHECK(static_cast<uint32_t>(y) == call.arguments[2].offset);
        return low_byte(call.result.offset);
    }

    static void notify(void* context, oa_ref32 ref, const gui::WindowNotify* note) {
        auto& s = screen(context);
        ++s.notices;
        OA_CHECK(ref == parent_id);
        OA_CHECK(note->source == control_id);
        if (s.drag) {
            const auto& call = s.drag[s.next++];
            OA_CHECK(call.called == scroll_drag_calls_notify);
            OA_CHECK(call.arguments[0].buffer == scroll_drag_owner);
            OA_CHECK(note->code == 3);
            OA_CHECK(note->value == 4);
        } else {
            OA_CHECK(note->code == 200);
            OA_CHECK(note->value == 0);
            OA_CHECK(s.desktop.leading[5] == 0);
        }
    }

    static int32_t measure(void* context, int32_t font, const char* text) {
        auto& s = screen(context);
        OA_CHECK(text == reinterpret_cast<char*>(s.text));
        ++s.measures;
        if (s.trim) {
            const auto& call = edit_trim_calls[s.next++];
            OA_CHECK(call.called == edit_trim_calls_measure);
            OA_CHECK(font == call.arguments[0].offset);
            OA_CHECK(call.arguments[3].buffer == edit_trim_dst);
            OA_CHECK(text[0] == 0);
            return 5;
        }
        const auto& call = edit_box_set_text_calls[s.next++];
        OA_CHECK(call.called == edit_box_set_text_calls_measure);
        OA_CHECK(font == call.arguments[0].offset);
        OA_CHECK(call.arguments[3].buffer == edit_box_set_text_dst);
        return 0;
    }

    static void erase(void* context, oa_ref32 ref, bool forward) {
        auto& s = screen(context);
        ++s.deletes;
        OA_CHECK(ref == control_id);
        if (s.trim) {
            const auto& call = edit_trim_calls[s.next++];
            OA_CHECK(call.called == edit_trim_calls_erase);
            OA_CHECK(forward == (call.arguments[1].offset != 0));
            reinterpret_cast<KingdomsEditBox*>(s.control)->window.width = 11;
            return;
        }
        const auto& call = s.key[s.next++];
        OA_CHECK(call.called == edit_box_on_key_calls_erase);
        OA_CHECK(call.arguments[0].buffer == edit_box_on_key_box);
        OA_CHECK(forward == (call.arguments[1].offset != 0));
    }

    static void insert(void* context, oa_ref32 ref, int32_t value) {
        auto& s = screen(context);
        const auto& call = s.key[s.next++];
        OA_CHECK(ref == control_id);
        OA_CHECK(call.called == edit_box_on_key_calls_insert_key);
        OA_CHECK(call.arguments[0].buffer == edit_box_on_key_box);
        OA_CHECK(value == call.arguments[1].offset);
    }

    static void beep(void* context) {
        auto& s = screen(context);
        OA_CHECK(s.key[s.next++].called == edit_box_on_key_calls_beep);
    }

    static bool shift(void* context, int32_t value) {
        auto& s = screen(context);
        const auto& call = s.parent_call[s.next++];
        OA_CHECK(call.called == edit_parent_calls_shift);
        OA_CHECK(value == call.arguments[0].offset);
        return low_byte(call.result.offset);
    }

    static oa_ref32 target(void* context, oa_ref32 owner, oa_ref32 from, bool backwards) {
        auto& s = screen(context);
        const auto& call = s.parent_call[s.next++];
        OA_CHECK(call.called == edit_parent_calls_target);
        OA_CHECK(owner == parent_id);
        OA_CHECK(from == control_id);
        OA_CHECK(backwards == low_byte(call.arguments[2].offset));
        OA_CHECK(call.result.buffer == edit_parent_box);
        return control_id;
    }

    static bool dispatch(void* context, oa_ref32 ref, const WindowMessage* event) {
        auto& s = screen(context);
        const auto& call = s.parent_call[s.next++];
        OA_CHECK(call.called == edit_parent_calls_focus);
        OA_CHECK(call.arguments[0].buffer == edit_parent_box);
        OA_CHECK(ref == control_id);
        OA_CHECK(event->code == 4);
        return true;
    }
};

void check_dock_class() {
    Screen screen;
    for (const auto& item : dock_bar_class_name_cases) {
        OA_CHECK(
            gui::dock_bar_class_name_is(dock_label(item.name), screen.access()) ==
            low_byte(item.result)
        );
    }
}

template <class Record, class Case, class Call>
void check_one_forward(
    const Case& item,
    const Call* calls,
    int32_t code,
    bool (*forward)(Record*, const WindowMessage*, const gui::ToolkitAccess&)
) {
    begin_case(item.name, {});
    Screen screen(case_buffer(sizeof(Record), 0));
    const auto& call = calls[item.first_call];
    screen.answer = low_byte(call.result.offset);
    screen.code = code;
    screen.expected_message = call.arguments[1].buffer < 0 ? nullptr : &screen.message;
    OA_CHECK(call.arguments[0].buffer == item.self.buffer);
    const auto before = snapshot(item.self.buffer);
    auto* self = reinterpret_cast<Record*>(screen.control);
    OA_CHECK(
        forward(self, item.event.buffer < 0 ? nullptr : &screen.message, screen.access()) ==
        low_byte(item.result)
    );
    OA_CHECK(screen.handles == static_cast<int>(item.call_count));
    check_same(item.self.buffer, before);
}

void check_forwards() {
    for (const auto& item : forward_down_cases)
        check_one_forward(item, forward_down_calls, 513, gui::sbutton_left_double);
    for (const auto& item : stage_left_double_cases)
        check_one_forward(item, stage_left_double_calls, 513, gui::stage_button_left_double);
    for (const auto& item : stage_right_down_cases)
        check_one_forward(item, stage_right_down_calls, 513, gui::stage_button_right_down);
    for (const auto& item : stage_right_up_cases)
        check_one_forward(item, stage_right_up_calls, 514, gui::stage_button_right_up);
    for (const auto& item : stage_right_double_cases)
        check_one_forward(item, stage_right_double_calls, 513, gui::stage_button_right_double);
}

void check_scroll_release() {
    for (const auto& item : scroll_release_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsWindow), 0));
        auto* button = reinterpret_cast<KingdomsWindow*>(screen.control);
        button->parent = item.button_parent;
        button->state_index = item.button_state;
        button->state_count = item.button_count;
        screen.desktop.leading[5] = 2;
        const auto initial = snapshot(scroll_release_button);
        const auto* event = item.event.buffer < 0 ? nullptr : &screen.message;
        OA_CHECK(
            gui::sbutton_handle_release(button, event, screen.access()) == low_byte(item.result)
        );
        OA_CHECK(screen.desktop.leading[5] == (item.call_count ? 0 : 2));
        OA_CHECK(screen.desktop_lookups == static_cast<int>(item.call_count));
        OA_CHECK(screen.notices == 0);
        check_memory(
            scroll_release_button,
            initial,
            scroll_release_changes,
            item.first_change,
            item.change_count
        );
    }
    KingdomsWindow button{};
    Screen screen(reinterpret_cast<uint8_t*>(&button));
    button.parent = 1;
    button.state_count = 3;
    screen.desktop.leading[5] = 2;
    OA_CHECK(gui::sbutton_handle_release(&button, &screen.message, screen.access()));
    OA_CHECK(screen.notices == 1);
}

void check_scroll_move() {
    for (const auto& item : scroll_move_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsWindow), 0));
        auto* button = reinterpret_cast<KingdomsWindow*>(screen.control);
        button->parent = item.button_parent;
        button->state_index = item.button_state;
        button->state_count = item.button_count;
        int desktop_calls = 0;
        int moves = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = scroll_move_calls[item.first_call + i];
            if (call.called == scroll_move_calls_captured) {
                screen.desktop.leading[5] = call.result.buffer == scroll_move_button ? 2 : 0;
                ++desktop_calls;
            } else if (call.called == scroll_move_calls_release) {
                ++desktop_calls;
            } else {
                ++moves;
                screen.code = 512;
                screen.answer = low_byte(call.result.offset);
                OA_CHECK(call.arguments[0].buffer == scroll_move_button);
                OA_CHECK(call.arguments[1].buffer == scroll_move_note);
                screen.expected_message = &screen.message;
            }
        }
        const auto initial = snapshot(scroll_move_button);
        screen.message.x = item.note_x;
        screen.message.y = item.note_y;
        screen.message.buttons = item.note_buttons;
        const auto* event = item.event.buffer < 0 ? nullptr : &screen.message;
        OA_CHECK(
            gui::sbutton_track_pointer(button, event, screen.access()) == low_byte(item.result)
        );
        OA_CHECK(screen.desktop_lookups == desktop_calls);
        OA_CHECK(screen.moves == moves);
        OA_CHECK(screen.desktop.leading[5] == 0);
        check_same(scroll_move_button, initial);
    }
}

void check_scroll_drag() {
    for (const auto& item : scroll_drag_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsWindow), 0));
        auto* button = reinterpret_cast<KingdomsWindow*>(screen.control);
        button->parent = item.button_parent.buffer == scroll_drag_owner ? 1 : 0;
        button->state_index = item.button_state;
        button->state_count = item.button_count;
        screen.desktop.leading[5] = 2;
        screen.message.x = item.note_x;
        screen.message.y = item.note_y;
        screen.message.buttons = item.note_buttons;
        screen.code = 512;
        screen.expected_message = &screen.message;
        screen.drag = scroll_drag_calls + item.first_call;
        if (item.call_count) {
            OA_CHECK(screen.drag[screen.next++].called == scroll_drag_calls_captured);
            if (screen.drag[screen.next].called == scroll_drag_calls_release)
                ++screen.next;
        }
        const auto before = snapshot(scroll_drag_button);
        OA_CHECK(
            gui::sbutton_track_pointer(button, &screen.message, screen.access()) ==
            low_byte(item.result)
        );
        OA_CHECK(screen.next == item.call_count);
        OA_CHECK(screen.moves == (item.button_state == 0 ? 1 : 0));
        OA_CHECK(screen.desktop.leading[5] == (screen.moves ? 0 : 2));
        check_memory(
            scroll_drag_button, before, scroll_drag_changes, item.first_change, item.change_count
        );
    }
}

const char* caption_source(const char* name, std::string& owned) {
    if (std::strcmp(name, "absent") == 0) {
        return nullptr;
    }
    if (std::strcmp(name, "empty") == 0) {
        owned.clear();
        return owned.c_str();
    }
    if (std::strcmp(name, "short") == 0) {
        owned = "Hi";
        return owned.c_str();
    }
    owned.assign(130, 'A');
    return owned.c_str();
}

void check_edit_caption() {
    for (const auto& item : edit_box_set_text_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsEditBox), 0));
        auto* source = case_buffer(160, 0);
        screen.text = case_buffer(128, 0xee);
        auto* box = reinterpret_cast<KingdomsEditBox*>(screen.control);
        box->window.width = item.box_width;
        box->inset = item.box_inset;
        box->text = Screen::text_id;
        box->limit_index = item.box_length;
        box->moving_index = item.box_caret;
        std::string owned;
        const char* incoming = caption_source(item.name, owned);
        if (incoming)
            std::memcpy(source, incoming, owned.size() + 1);
        screen.next = item.first_call;
        const auto box_initial = snapshot(edit_box_set_text_box);
        const auto source_initial = snapshot(edit_box_set_text_src);
        const auto text_initial = snapshot(edit_box_set_text_dst);
        gui::edit_box_set_text(
            box, incoming == nullptr ? nullptr : reinterpret_cast<char*>(source), screen.access()
        );
        OA_CHECK(screen.next == item.first_call + item.call_count);
        OA_CHECK(screen.deletes == 0);
        check_memory(
            edit_box_set_text_box,
            box_initial,
            edit_box_set_text_changes,
            item.first_change,
            item.change_count
        );
        check_memory(
            edit_box_set_text_dst,
            text_initial,
            edit_box_set_text_changes,
            item.first_change,
            item.change_count
        );
        check_same(edit_box_set_text_src, source_initial);
    }
    for (const auto& item : edit_trim_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsEditBox), 0));
        auto* source = case_buffer(160, 0);
        screen.text = case_buffer(128, 0xee);
        auto* box = reinterpret_cast<KingdomsEditBox*>(screen.control);
        box->window.width = item.box_width;
        box->inset = item.box_inset;
        box->text = Screen::text_id;
        screen.trim = true;
        screen.next = item.first_call;
        const auto before = snapshot(edit_trim_box);
        const auto text_before = snapshot(edit_trim_dst);
        gui::edit_box_set_text(box, reinterpret_cast<char*>(source), screen.access());
        OA_CHECK(screen.next == item.first_call + item.call_count);
        OA_CHECK(screen.deletes == 1);
        OA_CHECK(screen.measures == 2);
        check_memory(
            edit_trim_box, before, edit_trim_changes, item.first_change, item.change_count
        );
        check_memory(
            edit_trim_dst, text_before, edit_trim_changes, item.first_change, item.change_count
        );
    }
}

void check_edit_key() {
    for (const auto& item : edit_box_on_key_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsEditBox), 0));
        auto* box = reinterpret_cast<KingdomsEditBox*>(screen.control);
        box->window.parent = item.box_parent;
        box->limit_index = item.box_length;
        box->moving_index = item.box_caret;
        screen.key = edit_box_on_key_calls + item.first_call;
        screen.code = 6;
        screen.message.key = item.note_key;
        screen.expected_message = &screen.message;
        const auto initial = snapshot(edit_box_on_key_box);
        const auto* event = item.event.buffer < 0 ? nullptr : &screen.message;
        OA_CHECK(gui::edit_box_on_key(box, event, screen.access()) == low_byte(item.result));
        OA_CHECK(screen.next == item.call_count);
        check_memory(
            edit_box_on_key_box,
            initial,
            edit_box_on_key_changes,
            item.first_change,
            item.change_count
        );
    }
}

void check_edit_parent() {
    for (const auto& item : edit_parent_cases) {
        begin_case(item.name, {});
        Screen screen(case_buffer(sizeof(KingdomsEditBox), 0));
        auto* box = reinterpret_cast<KingdomsEditBox*>(screen.control);
        box->window.parent = item.box_parent.buffer == edit_parent_owner ? 1 : 0;
        box->limit_index = item.box_length;
        box->moving_index = item.box_caret;
        screen.parent_call = edit_parent_calls + item.first_call;
        screen.code = 6;
        screen.message.key = item.note_key;
        screen.expected_message = &screen.message;
        const auto before = snapshot(edit_parent_box);
        OA_CHECK(
            gui::edit_box_on_key(box, &screen.message, screen.access()) == low_byte(item.result)
        );
        OA_CHECK(screen.next == item.call_count);
        OA_CHECK(screen.desktop.leading[4] == (item.note_key == 9 ? 2 : 0));
        check_same(edit_parent_box, before);
    }
}

void check_stream_bounds() {
    begin_case("missing saved text", {});
    oa::kingdoms::KingdomsStageButton stage{};
    std::istringstream truncated("1 3");
    OA_CHECK(gui::stage_button_load_state(&stage, truncated, construction()) == &stage);
    OA_CHECK(truncated.fail());
    OA_CHECK(stage.latched_state == 3);
    OA_CHECK(stage.latched_text == 0);
    for (int length : {-1, 0, 127, 128}) {
        begin_case("text length", {});
        g_driver.use_expect = false;
        g_driver.text_ref = 1;
        g_driver.text_buf = case_buffer(128, 0xee);
        KingdomsEditBox box{};
        std::istringstream stream(
            "1 " + std::to_string(length) + " " + std::string(length == 127 ? 127 : 0, 'a') +
            " 1 2 3 4"
        );
        OA_CHECK(gui::edit_box_load_from_stream(&box, stream, construction()) == &box);
        if (length == 0 || length == 127) {
            OA_CHECK(!stream.fail());
            OA_CHECK(g_driver.text_buf[length] == 0);
            OA_CHECK(g_driver.tail_calls == 1);
        } else {
            OA_CHECK(stream.fail());
            OA_CHECK(g_driver.tail_calls == 0);
        }
    }
    begin_case("unavailable text storage", {});
    g_driver.use_expect = false;
    KingdomsEditBox box{};
    std::istringstream stream("1 1 x 1 2 3 4");
    OA_CHECK(gui::edit_box_load_from_stream(&box, stream, construction()) == &box);
    OA_CHECK(stream.fail());
    OA_CHECK(g_driver.tail_calls == 0);
}

} // namespace

int main() {
    check_window_create();
    check_single_create();
    check_grid_create();
    check_page_create();
    check_sbutton_construct();
    check_stage_construct();
    check_edit_construct();
    check_edit_destroy();
    check_sbutton_load();
    check_stage_load();
    check_edit_load();
    check_state_index();
    check_state_name();
    check_sbutton_write();
    check_stage_save();
    check_edit_write();
    check_dock_class();
    check_forwards();
    check_scroll_release();
    check_scroll_move();
    check_scroll_drag();
    check_edit_caption();
    check_edit_key();
    check_edit_parent();
    check_stream_bounds();
    release_maps();
    return oa::test::check_exit_status();
}
