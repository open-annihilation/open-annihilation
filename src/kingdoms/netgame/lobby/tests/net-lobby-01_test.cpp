// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Connection dialogs, battle menu, session descriptions and player colours.
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/netgame/lobby.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::lobby;

// clang-format off
// Reference cases, generated: set zwvhhnhttx, 3 cases. Do not edit by hand.
enum AddressClickBuffer : int8_t { address_click_form, address_click_click, address_click_edit, address_click_data };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddressClickRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AddressClickCase {
    const char* name{};
    AddressClickRef in_form{};
    AddressClickRef in_click{};
    AddressClickRef form_edit{};
    AddressClickRef click_source{};
    AddressClickRef edit_chars{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    uint8_t data_bytes_in[64]{};
    /// Index into address_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into address_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AddressClickCase address_click_cases[] = {
    {"Ok", {address_click_form, 0}, {address_click_click, 0}, {address_click_edit, 0}, {-1, 42}, {address_click_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 1, 0, 5},
    {"Cancel", {address_click_form, 0}, {address_click_click, 0}, {address_click_edit, 0}, {-1, 42}, {address_click_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 1, 1, 5, 2},
    {"Help", {address_click_form, 0}, {address_click_click, 0}, {address_click_edit, 0}, {-1, 42}, {address_click_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 2, 0, 7, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AddressClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AddressClickChange address_click_changes[] = {
    {address_click_form, 23, 0x01},
    {address_click_form, 23, 0x01},
};
enum AddressClickCalled : uint8_t { address_click_calls_named, address_click_calls_find, address_click_calls_copy, address_click_calls_save, address_click_calls_open };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddressClickCall {
    AddressClickCalled called{};
    uint8_t argument_count{};
    AddressClickRef arguments[3]{};
    AddressClickRef result{};
};
inline constexpr AddressClickCall address_click_calls[] = {
    {address_click_calls_named, 2, {{-1, 42}, {-3, 0}}, {-1, 1}},
    {address_click_calls_find, 3, {{address_click_form, 0}, {-3, 0}, {-3, 0}}, {address_click_edit, 0}},
    {address_click_calls_copy, 3, {{-3, 0}, {address_click_data, 1}, {-1, 16}}, {-1, 0}},
    {address_click_calls_save, 2, {{address_click_form, 0}, {-1, 0}}, {-1, 0}},
    {address_click_calls_open, 0, {}, {-1, 0}},
    {address_click_calls_named, 2, {{-1, 42}, {-3, 0}}, {-1, 0}},
    {address_click_calls_named, 2, {{-1, 42}, {-3, 0}}, {-1, 1}},
    {address_click_calls_named, 2, {{-1, 42}, {-3, 0}}, {-1, 0}},
    {address_click_calls_named, 2, {{-1, 42}, {-3, 0}}, {-1, 0}},
};
// End of reference cases zwvhhnhttx.

// Reference cases, generated: set nvhvykhwjh, 4 cases. Do not edit by hand.
enum AddressValueBuffer : int8_t { address_value_form, address_value_edit, address_value_data, address_value_scratch };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddressValueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AddressValueCase {
    const char* name{};
    AddressValueRef in_form{};
    uint32_t load{};
    AddressValueRef form_edit{};
    AddressValueRef edit_chars{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    uint8_t data_bytes_in[64]{};
    /// Index into address_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into address_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AddressValueCase address_value_cases[] = {
    {"127.0.0.1", {address_value_form, 0}, 1u, {address_value_edit, 0}, {address_value_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 9, 0, 5},
    {"255.255.255.255", {address_value_form, 0}, 1u, {address_value_edit, 0}, {address_value_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 9, 15, 5, 5},
    {"empty", {address_value_form, 0}, 1u, {address_value_edit, 0}, {address_value_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 24, 0, 10, 5},
    {"save", {address_value_form, 0}, 0u, {address_value_edit, 0}, {address_value_data, 1}, 17u, 17u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 24, 0, 15, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AddressValueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AddressValueChange address_value_changes[] = {
    {address_value_scratch, 0, 0x31},
    {address_value_scratch, 1, 0x32},
    {address_value_scratch, 2, 0x37},
    {address_value_scratch, 3, 0x2e},
    {address_value_scratch, 4, 0x30},
    {address_value_scratch, 5, 0x2e},
    {address_value_scratch, 6, 0x30},
    {address_value_scratch, 7, 0x2e},
    {address_value_scratch, 8, 0x31},
    {address_value_scratch, 0, 0x32},
    {address_value_scratch, 1, 0x35},
    {address_value_scratch, 2, 0x35},
    {address_value_scratch, 3, 0x2e},
    {address_value_scratch, 4, 0x32},
    {address_value_scratch, 5, 0x35},
    {address_value_scratch, 6, 0x35},
    {address_value_scratch, 7, 0x2e},
    {address_value_scratch, 8, 0x32},
    {address_value_scratch, 9, 0x35},
    {address_value_scratch, 10, 0x35},
    {address_value_scratch, 11, 0x2e},
    {address_value_scratch, 12, 0x32},
    {address_value_scratch, 13, 0x35},
    {address_value_scratch, 14, 0x35},
};
enum AddressValueCalled : uint8_t { address_value_calls_begin, address_value_calls_option, address_value_calls_copy, address_value_calls_reserve, address_value_calls_display, address_value_calls_end };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddressValueCall {
    AddressValueCalled called{};
    uint8_t argument_count{};
    AddressValueRef arguments[5]{};
    AddressValueRef result{};
};
inline constexpr AddressValueCall address_value_calls[] = {
    {address_value_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {address_value_calls_option, 5, {{-2, 0}, {-3, 0}, {-3, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {address_value_calls_reserve, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 1}},
    {address_value_calls_display, 5, {{address_value_edit, 0}, {-3, 0}, {address_value_scratch, 0}, {-1, 9}, {-1, 31}}, {-1, 0}},
    {address_value_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {address_value_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {address_value_calls_option, 5, {{-2, 0}, {-3, 0}, {-3, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {address_value_calls_reserve, 3, {{-2, 0}, {-1, 15}, {-1, 1}}, {-1, 1}},
    {address_value_calls_display, 5, {{address_value_edit, 0}, {-3, 0}, {address_value_scratch, 0}, {-1, 15}, {-1, 31}}, {-1, 0}},
    {address_value_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {address_value_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {address_value_calls_option, 5, {{-2, 0}, {-3, 0}, {-3, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {address_value_calls_reserve, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {address_value_calls_display, 5, {{address_value_edit, 0}, {-3, 0}, {address_value_scratch, 0}, {-1, 0}, {-1, 31}}, {-1, 0}},
    {address_value_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {address_value_calls_begin, 3, {{-2, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {address_value_calls_copy, 3, {{-3, 0}, {address_value_data, 1}, {-1, 16}}, {-1, 0}},
    {address_value_calls_option, 5, {{-2, 0}, {-3, 0}, {-3, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {address_value_calls_end, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases nvhvykhwjh.

// Reference cases, generated: set zgqnskkjwz, 1 case. Do not edit by hand.
enum AskAddressBuffer : int8_t { ask_address_form };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AskAddressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AskAddressCase {
    AskAddressRef in_form{};
    AskAddressRef result{};
    /// Index into ask_address_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ask_address_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AskAddressCase ask_address_cases[] = {
    {{ask_address_form, 0}, {ask_address_form, 0}, 0, 8, 0, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AskAddressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AskAddressChange ask_address_changes[] = {
    {ask_address_form, 0, 0x38},
    {ask_address_form, 1, 0x05},
    {ask_address_form, 2, 0x5f},
    {ask_address_form, 3, 0x00},
    {ask_address_form, 161, 0x17},
    {ask_address_form, 162, 0x00},
    {ask_address_form, 163, 0x00},
    {ask_address_form, 164, 0x00},
};
enum AskAddressCalled : uint8_t { ask_address_calls_build, ask_address_calls_find, ask_address_calls_options };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AskAddressCall {
    AskAddressCalled called{};
    uint8_t argument_count{};
    AskAddressRef arguments[5]{};
    AskAddressRef result{};
};
inline constexpr AskAddressCall ask_address_calls[] = {
    {ask_address_calls_build, 5, {{ask_address_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {ask_address_form, 0}},
    {ask_address_calls_find, 3, {{ask_address_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
    {ask_address_calls_options, 2, {{ask_address_form, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases zgqnskkjwz.

// Reference cases, generated: set yyjsymmxnv, 2 cases. Do not edit by hand.
enum BattlePasswordBuffer : int8_t { battle_password_form };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattlePasswordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BattlePasswordCase {
    BattlePasswordRef in_form{};
    uint32_t battle{};
    uint32_t first{};
    uint32_t second{};
    BattlePasswordRef result{};
    /// Index into battle_password_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_password_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BattlePasswordCase battle_password_cases[] = {
    {{battle_password_form, 0}, 2184468088u, 47u, 92u, {battle_password_form, 0}, 0, 41, 0, 4},
    {{battle_password_form, 0}, 0u, 80u, 0u, {battle_password_form, 0}, 41, 41, 4, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattlePasswordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BattlePasswordChange battle_password_changes[] = {
    {battle_password_form, 0, 0x78},
    {battle_password_form, 1, 0xc2},
    {battle_password_form, 2, 0x5e},
    {battle_password_form, 3, 0x00},
    {battle_password_form, 161, 0x82},
    {battle_password_form, 165, 0x00},
    {battle_password_form, 166, 0x00},
    {battle_password_form, 167, 0x00},
    {battle_password_form, 168, 0x00},
    {battle_password_form, 169, 0x00},
    {battle_password_form, 170, 0x00},
    {battle_password_form, 171, 0x00},
    {battle_password_form, 172, 0x00},
    {battle_password_form, 173, 0x00},
    {battle_password_form, 174, 0x00},
    {battle_password_form, 175, 0x00},
    {battle_password_form, 176, 0x00},
    {battle_password_form, 177, 0x15},
    {battle_password_form, 178, 0x00},
    {battle_password_form, 179, 0x00},
    {battle_password_form, 180, 0x00},
    {battle_password_form, 181, 0x16},
    {battle_password_form, 182, 0x00},
    {battle_password_form, 183, 0x00},
    {battle_password_form, 184, 0x00},
    {battle_password_form, 185, 0x17},
    {battle_password_form, 186, 0x00},
    {battle_password_form, 187, 0x00},
    {battle_password_form, 188, 0x00},
    {battle_password_form, 189, 0x78},
    {battle_password_form, 190, 0x56},
    {battle_password_form, 191, 0x34},
    {battle_password_form, 192, 0x82},
    {battle_password_form, 193, 0x5c},
    {battle_password_form, 194, 0x00},
    {battle_password_form, 195, 0x00},
    {battle_password_form, 196, 0x00},
    {battle_password_form, 197, 0x2f},
    {battle_password_form, 198, 0x00},
    {battle_password_form, 199, 0x00},
    {battle_password_form, 200, 0x00},
    {battle_password_form, 0, 0x78},
    {battle_password_form, 1, 0xc2},
    {battle_password_form, 2, 0x5e},
    {battle_password_form, 3, 0x00},
    {battle_password_form, 161, 0x00},
    {battle_password_form, 165, 0x00},
    {battle_password_form, 166, 0x00},
    {battle_password_form, 167, 0x00},
    {battle_password_form, 168, 0x00},
    {battle_password_form, 169, 0x00},
    {battle_password_form, 170, 0x00},
    {battle_password_form, 171, 0x00},
    {battle_password_form, 172, 0x00},
    {battle_password_form, 173, 0x00},
    {battle_password_form, 174, 0x00},
    {battle_password_form, 175, 0x00},
    {battle_password_form, 176, 0x00},
    {battle_password_form, 177, 0x00},
    {battle_password_form, 178, 0x00},
    {battle_password_form, 179, 0x00},
    {battle_password_form, 180, 0x00},
    {battle_password_form, 181, 0x16},
    {battle_password_form, 182, 0x00},
    {battle_password_form, 183, 0x00},
    {battle_password_form, 184, 0x00},
    {battle_password_form, 185, 0x00},
    {battle_password_form, 186, 0x00},
    {battle_password_form, 187, 0x00},
    {battle_password_form, 188, 0x00},
    {battle_password_form, 189, 0x00},
    {battle_password_form, 190, 0x00},
    {battle_password_form, 191, 0x00},
    {battle_password_form, 192, 0x00},
    {battle_password_form, 193, 0x00},
    {battle_password_form, 194, 0x00},
    {battle_password_form, 195, 0x00},
    {battle_password_form, 196, 0x00},
    {battle_password_form, 197, 0x50},
    {battle_password_form, 198, 0x00},
    {battle_password_form, 199, 0x00},
    {battle_password_form, 200, 0x00},
};
enum BattlePasswordCalled : uint8_t { battle_password_calls_build, battle_password_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattlePasswordCall {
    BattlePasswordCalled called{};
    uint8_t argument_count{};
    BattlePasswordRef arguments[5]{};
    BattlePasswordRef result{};
};
inline constexpr BattlePasswordCall battle_password_calls[] = {
    {battle_password_calls_build, 5, {{battle_password_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {battle_password_form, 0}},
    {battle_password_calls_find, 3, {{battle_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 21}},
    {battle_password_calls_find, 3, {{battle_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 22}},
    {battle_password_calls_find, 3, {{battle_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
    {battle_password_calls_build, 5, {{battle_password_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {battle_password_form, 0}},
    {battle_password_calls_find, 3, {{battle_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {battle_password_calls_find, 3, {{battle_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 22}},
    {battle_password_calls_find, 3, {{battle_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases yyjsymmxnv.

// Reference cases, generated: set hqzmyxzrnw, 4 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConfirmGameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ConfirmGameCase {
    uint32_t reply{};
    /// Index into confirm_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ConfirmGameCase confirm_game_cases[] = {
    {4u, 0, 1},
    {3u, 1, 0},
    {5u, 1, 0},
    {260u, 1, 0},
};
enum ConfirmGameCalled : uint8_t { confirm_game_calls_open };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConfirmGameCall {
    ConfirmGameCalled called{};
    uint8_t argument_count{};
    ConfirmGameRef arguments[1]{};
    ConfirmGameRef result{};
};
inline constexpr ConfirmGameCall confirm_game_calls[] = {
    {confirm_game_calls_open, 0, {}, {-1, 0}},
};
// End of reference cases hqzmyxzrnw.

// Reference cases, generated: set jpttzxmyym, 2 cases. Do not edit by hand.
enum HostFormBuffer : int8_t { host_form_form };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostFormRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostFormCase {
    HostFormRef in_form{};
    HostFormRef result{};
    /// Index into host_form_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into host_form_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HostFormCase host_form_cases[] = {
    {{host_form_form, 0}, {host_form_form, 0}, 0, 20, 0, 7},
    {{host_form_form, 0}, {host_form_form, 0}, 20, 20, 7, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostFormChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostFormChange host_form_changes[] = {
    {host_form_form, 0, 0xcc},
    {host_form_form, 1, 0x07},
    {host_form_form, 2, 0x5f},
    {host_form_form, 3, 0x00},
    {host_form_form, 161, 0x15},
    {host_form_form, 162, 0x00},
    {host_form_form, 163, 0x00},
    {host_form_form, 164, 0x00},
    {host_form_form, 165, 0x16},
    {host_form_form, 166, 0x00},
    {host_form_form, 167, 0x00},
    {host_form_form, 168, 0x00},
    {host_form_form, 169, 0x17},
    {host_form_form, 170, 0x00},
    {host_form_form, 171, 0x00},
    {host_form_form, 172, 0x00},
    {host_form_form, 173, 0x18},
    {host_form_form, 174, 0x00},
    {host_form_form, 175, 0x00},
    {host_form_form, 176, 0x00},
    {host_form_form, 0, 0xcc},
    {host_form_form, 1, 0x07},
    {host_form_form, 2, 0x5f},
    {host_form_form, 3, 0x00},
    {host_form_form, 161, 0x15},
    {host_form_form, 162, 0x00},
    {host_form_form, 163, 0x00},
    {host_form_form, 164, 0x00},
    {host_form_form, 165, 0x16},
    {host_form_form, 166, 0x00},
    {host_form_form, 167, 0x00},
    {host_form_form, 168, 0x00},
    {host_form_form, 169, 0x17},
    {host_form_form, 170, 0x00},
    {host_form_form, 171, 0x00},
    {host_form_form, 172, 0x00},
    {host_form_form, 173, 0x00},
    {host_form_form, 174, 0x00},
    {host_form_form, 175, 0x00},
    {host_form_form, 176, 0x00},
};
enum HostFormCalled : uint8_t { host_form_calls_build, host_form_calls_find, host_form_calls_center, host_form_calls_options };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HostFormCall {
    HostFormCalled called{};
    uint8_t argument_count{};
    HostFormRef arguments[5]{};
    HostFormRef result{};
};
inline constexpr HostFormCall host_form_calls[] = {
    {host_form_calls_build, 5, {{host_form_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {host_form_form, 0}},
    {host_form_calls_center, 2, {{host_form_form, 0}, {-1, 1}}, {-1, 0}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 21}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 22}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 24}},
    {host_form_calls_options, 2, {{host_form_form, 0}, {-1, 1}}, {-1, 0}},
    {host_form_calls_build, 5, {{host_form_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {host_form_form, 0}},
    {host_form_calls_center, 2, {{host_form_form, 0}, {-1, 1}}, {-1, 0}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 21}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 22}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
    {host_form_calls_find, 3, {{host_form_form, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {host_form_calls_options, 2, {{host_form_form, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases jpttzxmyym.

// Reference cases, generated: set jtkgkptnyq, 8 cases. Do not edit by hand.
enum HostOptionsBuffer : int8_t { host_options_form, host_options_player, host_options_game, host_options_password, host_options_side, host_options_data, host_options_scratch };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HostOptionsCase {
    const char* name{};
    HostOptionsRef in_form{};
    uint32_t load{};
    HostOptionsRef form_player{};
    HostOptionsRef form_game{};
    HostOptionsRef form_password{};
    HostOptionsRef form_side{};
    HostOptionsRef player_chars{};
    uint32_t player_length{};
    uint32_t player_capacity{};
    HostOptionsRef game_chars{};
    uint32_t game_length{};
    uint32_t game_capacity{};
    HostOptionsRef password_chars{};
    uint32_t password_length{};
    uint32_t password_capacity{};
    uint32_t side_state{};
    uint8_t data_bytes_in[64]{};
    uint32_t mode{};
    uint32_t launch_player{};
    uint32_t launch_game{};
    uint32_t launch_password{};
    bool mode_written{};
    uint32_t mode_after{};
    bool launch_player_written{};
    uint32_t launch_player_after{};
    bool launch_game_written{};
    uint32_t launch_game_after{};
    bool launch_password_written{};
    uint32_t launch_password_after{};
    /// Index into host_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into host_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HostOptionsCase host_options_cases[] = {
    {"checked", {host_options_form, 0}, 1u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {host_options_side, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 4u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 0, 4, 0, 15},
    {"unchecked", {host_options_form, 0}, 1u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {host_options_side, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 3u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 4, 4, 15, 15},
    {"launch", {host_options_form, 0}, 1u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {host_options_side, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 3u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 8, 2, 30, 15},
    {"no expansion", {host_options_form, 0}, 1u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {host_options_side, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 3u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 2u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 10, 4, 45, 14},
    {"no checkbox", {host_options_form, 0}, 1u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {-1, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 0u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 14, 4, 59, 13},
    {"save checked", {host_options_form, 0}, 0u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {host_options_side, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 4u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 18, 0, 72, 10},
    {"save unchecked", {host_options_form, 0}, 0u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {host_options_side, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 3u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 18, 0, 82, 10},
    {"save unavailable", {host_options_form, 0}, 0u, {host_options_player, 0}, {host_options_game, 0}, {host_options_password, 0}, {-1, 0}, {host_options_data, 1}, 17u, 17u, {host_options_data, 21}, 17u, 17u, {host_options_data, 41}, 17u, 17u, 0u, {0u, 97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 6649171u, 6649921u, 74u, false, 0, false, 0, false, 0, false, 0, 18, 0, 92, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostOptionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HostOptionsChange host_options_changes[] = {
    {host_options_scratch, 0, 0x4c},
    {host_options_scratch, 1, 0x61},
    {host_options_scratch, 2, 0x6e},
    {host_options_scratch, 3, 0x65},
    {host_options_scratch, 0, 0x4c},
    {host_options_scratch, 1, 0x61},
    {host_options_scratch, 2, 0x6e},
    {host_options_scratch, 3, 0x65},
    {host_options_scratch, 0, 0x4a},
    {host_options_scratch, 2, 0x65},
    {host_options_scratch, 0, 0x4c},
    {host_options_scratch, 1, 0x61},
    {host_options_scratch, 2, 0x6e},
    {host_options_scratch, 3, 0x65},
    {host_options_scratch, 0, 0x4c},
    {host_options_scratch, 1, 0x61},
    {host_options_scratch, 2, 0x6e},
    {host_options_scratch, 3, 0x65},
};
enum HostOptionsCalled : uint8_t { host_options_calls_begin, host_options_calls_option, host_options_calls_copy, host_options_calls_reserve, host_options_calls_assign, host_options_calls_display, host_options_calls_available, host_options_calls_allow, host_options_calls_state, host_options_calls_end };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HostOptionsCall {
    HostOptionsCalled called{};
    uint8_t argument_count{};
    HostOptionsRef arguments[5]{};
    HostOptionsRef result{};
};
inline constexpr HostOptionsCall host_options_calls[] = {
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_player, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_game, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_password, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_allow, 4, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_state, 2, {{host_options_side, 0}, {-1, 4}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_player, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_game, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_password, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_allow, 4, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_state, 2, {{host_options_side, 0}, {-1, 3}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 0}},
    {host_options_calls_display, 5, {{host_options_player, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 3}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 3}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_game, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 3}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_password, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 1}, {-1, 31}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_allow, 4, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_state, 2, {{host_options_side, 0}, {-1, 3}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_player, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_game, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_password, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 0}},
    {host_options_calls_state, 2, {{host_options_side, 0}, {-1, 0}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_player, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_game, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_reserve, 3, {{-2, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {host_options_calls_display, 5, {{host_options_password, 0}, {-3, 0}, {host_options_scratch, 0}, {-1, 4}, {-1, 31}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_allow, 4, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 1}, {-1, 16}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 21}, {-1, 16}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 41}, {-1, 16}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_allow, 4, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 1}, {-1, 16}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 21}, {-1, 16}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 41}, {-1, 16}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 1}},
    {host_options_calls_allow, 4, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
    {host_options_calls_begin, 3, {{-2, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 1}, {-1, 16}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 21}, {-1, 16}}, {-1, 0}},
    {host_options_calls_copy, 3, {{-2, 0}, {host_options_data, 41}, {-1, 16}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {host_options_calls_available, 0, {}, {-1, 0}},
    {host_options_calls_end, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases jtkgkptnyq.

// Reference cases, generated: set rnpjvjshkm, 4 cases. Do not edit by hand.
enum LaunchGameBuffer : int8_t { launch_game_screen };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LaunchGameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LaunchGameCase {
    uint32_t reply{};
    /// Index into launch_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LaunchGameCase launch_game_cases[] = {
    {4u, 0, 3},
    {3u, 3, 1},
    {4u, 4, 1},
    {260u, 5, 1},
};
enum LaunchGameCalled : uint8_t { launch_game_calls_lookup, launch_game_calls_start, launch_game_calls_exit_front };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LaunchGameCall {
    LaunchGameCalled called{};
    uint8_t argument_count{};
    LaunchGameRef arguments[4]{};
    LaunchGameRef result{};
};
inline constexpr LaunchGameCall launch_game_calls[] = {
    {launch_game_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {launch_game_screen, 0}},
    {launch_game_calls_start, 4, {{-1, 1}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 4294967295}},
    {launch_game_calls_exit_front, 0, {}, {-1, 0}},
    {launch_game_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {launch_game_screen, 0}},
    {launch_game_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {launch_game_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {launch_game_screen, 0}},
};
// End of reference cases rnpjvjshkm.

// Reference cases, generated: set tzwxvjyrph, 2 cases. Do not edit by hand.
enum RoomPasswordBuffer : int8_t { room_password_form };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomPasswordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RoomPasswordCase {
    RoomPasswordRef in_form{};
    uint32_t room{};
    uint32_t owner{};
    RoomPasswordRef result{};
    /// Index into room_password_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_password_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RoomPasswordCase room_password_cases[] = {
    {{room_password_form, 0}, 4262553173u, 5430u, {room_password_form, 0}, 0, 37, 0, 4},
    {{room_password_form, 0}, 0u, 0u, {room_password_form, 0}, 37, 37, 4, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomPasswordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RoomPasswordChange room_password_changes[] = {
    {room_password_form, 0, 0xf8},
    {room_password_form, 1, 0xd1},
    {room_password_form, 2, 0x5e},
    {room_password_form, 3, 0x00},
    {room_password_form, 161, 0xfe},
    {room_password_form, 165, 0x00},
    {room_password_form, 166, 0x00},
    {room_password_form, 167, 0x00},
    {room_password_form, 168, 0x00},
    {room_password_form, 169, 0x00},
    {room_password_form, 170, 0x00},
    {room_password_form, 171, 0x00},
    {room_password_form, 172, 0x00},
    {room_password_form, 173, 0x00},
    {room_password_form, 174, 0x00},
    {room_password_form, 175, 0x00},
    {room_password_form, 176, 0x00},
    {room_password_form, 177, 0x15},
    {room_password_form, 178, 0x00},
    {room_password_form, 179, 0x00},
    {room_password_form, 180, 0x00},
    {room_password_form, 181, 0x16},
    {room_password_form, 182, 0x00},
    {room_password_form, 183, 0x00},
    {room_password_form, 184, 0x00},
    {room_password_form, 185, 0x17},
    {room_password_form, 186, 0x00},
    {room_password_form, 187, 0x00},
    {room_password_form, 188, 0x00},
    {room_password_form, 189, 0x55},
    {room_password_form, 190, 0x66},
    {room_password_form, 191, 0x11},
    {room_password_form, 192, 0xfe},
    {room_password_form, 193, 0x36},
    {room_password_form, 194, 0x15},
    {room_password_form, 195, 0x00},
    {room_password_form, 196, 0x00},
    {room_password_form, 0, 0xf8},
    {room_password_form, 1, 0xd1},
    {room_password_form, 2, 0x5e},
    {room_password_form, 3, 0x00},
    {room_password_form, 161, 0x00},
    {room_password_form, 165, 0x00},
    {room_password_form, 166, 0x00},
    {room_password_form, 167, 0x00},
    {room_password_form, 168, 0x00},
    {room_password_form, 169, 0x00},
    {room_password_form, 170, 0x00},
    {room_password_form, 171, 0x00},
    {room_password_form, 172, 0x00},
    {room_password_form, 173, 0x00},
    {room_password_form, 174, 0x00},
    {room_password_form, 175, 0x00},
    {room_password_form, 176, 0x00},
    {room_password_form, 177, 0x15},
    {room_password_form, 178, 0x00},
    {room_password_form, 179, 0x00},
    {room_password_form, 180, 0x00},
    {room_password_form, 181, 0x16},
    {room_password_form, 182, 0x00},
    {room_password_form, 183, 0x00},
    {room_password_form, 184, 0x00},
    {room_password_form, 185, 0x17},
    {room_password_form, 186, 0x00},
    {room_password_form, 187, 0x00},
    {room_password_form, 188, 0x00},
    {room_password_form, 189, 0x00},
    {room_password_form, 190, 0x00},
    {room_password_form, 191, 0x00},
    {room_password_form, 192, 0x00},
    {room_password_form, 193, 0x00},
    {room_password_form, 194, 0x00},
    {room_password_form, 195, 0x00},
    {room_password_form, 196, 0x00},
};
enum RoomPasswordCalled : uint8_t { room_password_calls_build, room_password_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomPasswordCall {
    RoomPasswordCalled called{};
    uint8_t argument_count{};
    RoomPasswordRef arguments[5]{};
    RoomPasswordRef result{};
};
inline constexpr RoomPasswordCall room_password_calls[] = {
    {room_password_calls_build, 5, {{room_password_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {room_password_form, 0}},
    {room_password_calls_find, 3, {{room_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 21}},
    {room_password_calls_find, 3, {{room_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 22}},
    {room_password_calls_find, 3, {{room_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
    {room_password_calls_build, 5, {{room_password_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {room_password_form, 0}},
    {room_password_calls_find, 3, {{room_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 21}},
    {room_password_calls_find, 3, {{room_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 22}},
    {room_password_calls_find, 3, {{room_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
};
// End of reference cases tzwxvjyrph.

// Reference cases, generated: set yywvxpzgqw, 2 cases. Do not edit by hand.
enum SelectGameBuffer : int8_t { select_game_screen };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectGameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectGameCase {
    /// Index into select_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectGameCase select_game_cases[] = {
    {0, 7},
    {7, 5},
};
enum SelectGameCalled : uint8_t { select_game_calls_lock, select_game_calls_acquire, select_game_calls_lookup, select_game_calls_address, select_game_calls_summary, select_game_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectGameCall {
    SelectGameCalled called{};
    uint8_t argument_count{};
    SelectGameRef arguments[2]{};
    SelectGameRef result{};
};
inline constexpr SelectGameCall select_game_calls[] = {
    {select_game_calls_lock, 0, {}, {-1, 77}},
    {select_game_calls_acquire, 1, {{-1, 77}}, {-1, 0}},
    {select_game_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {select_game_screen, 0}},
    {select_game_calls_address, 2, {{select_game_screen, 0}, {-3, 0}}, {-1, 0}},
    {select_game_calls_summary, 1, {{select_game_screen, 0}}, {-1, 0}},
    {select_game_calls_lock, 0, {}, {-1, 77}},
    {select_game_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {select_game_calls_lock, 0, {}, {-1, 77}},
    {select_game_calls_acquire, 1, {{-1, 77}}, {-1, 0}},
    {select_game_calls_lookup, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {select_game_calls_lock, 0, {}, {-1, 77}},
    {select_game_calls_release, 1, {{-1, 77}}, {-1, 0}},
};
// End of reference cases yywvxpzgqw.

// Reference cases, generated: set kskmynrjqx, 2 cases. Do not edit by hand.
enum TcpPasswordBuffer : int8_t { tcp_password_form };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TcpPasswordRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TcpPasswordCase {
    TcpPasswordRef in_form{};
    uint32_t code{};
    TcpPasswordRef result{};
    /// Index into tcp_password_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tcp_password_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TcpPasswordCase tcp_password_cases[] = {
    {{tcp_password_form, 0}, 304217837u, {tcp_password_form, 0}, 0, 10, 0, 2},
    {{tcp_password_form, 0}, 0u, {tcp_password_form, 0}, 10, 10, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TcpPasswordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TcpPasswordChange tcp_password_changes[] = {
    {tcp_password_form, 0, 0xdc},
    {tcp_password_form, 1, 0x05},
    {tcp_password_form, 2, 0x5f},
    {tcp_password_form, 3, 0x00},
    {tcp_password_form, 177, 0x17},
    {tcp_password_form, 178, 0x00},
    {tcp_password_form, 179, 0x00},
    {tcp_password_form, 180, 0x00},
    {tcp_password_form, 181, 0xed},
    {tcp_password_form, 182, 0xfe},
    {tcp_password_form, 0, 0xdc},
    {tcp_password_form, 1, 0x05},
    {tcp_password_form, 2, 0x5f},
    {tcp_password_form, 3, 0x00},
    {tcp_password_form, 177, 0x00},
    {tcp_password_form, 178, 0x00},
    {tcp_password_form, 179, 0x00},
    {tcp_password_form, 180, 0x00},
    {tcp_password_form, 181, 0x00},
    {tcp_password_form, 182, 0x00},
};
enum TcpPasswordCalled : uint8_t { tcp_password_calls_build, tcp_password_calls_find };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TcpPasswordCall {
    TcpPasswordCalled called{};
    uint8_t argument_count{};
    TcpPasswordRef arguments[5]{};
    TcpPasswordRef result{};
};
inline constexpr TcpPasswordCall tcp_password_calls[] = {
    {tcp_password_calls_build, 5, {{tcp_password_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {tcp_password_form, 0}},
    {tcp_password_calls_find, 3, {{tcp_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 23}},
    {tcp_password_calls_build, 5, {{tcp_password_form, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {tcp_password_form, 0}},
    {tcp_password_calls_find, 3, {{tcp_password_form, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases kskmynrjqx.

// clang-format on

namespace dialogs {
namespace front = ui::frontend;
namespace messages = front::messages;
namespace screens = front::screens;

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    screens::ScreenMenuState menu{};
    screens::ScreenHooks screens{};
    ui::gui::DesktopRecords desktop{};
    platform::Options options{};
    BattleRoomHooks hooks{};
    BattleRoom room{*game, menu, screens, desktop, options, hooks, {51, 52, 53, 54, 55}};
    KingdomsSingleEdit edits[3]{};
    KingdomsCheckBox box{};
    KingdomsWindow sender{};
    std::array<oa_ref32, 4> children{};
    std::array<std::string, 4> names{};
    std::string clicked{};
    std::string path{};
    std::string events{};
    std::string classes{};
    std::array<std::string, 3> shown{};
    std::string edit_order{};
    std::array<uint8_t, 64> text{};
    uint32_t child_count{};
    unsigned moves{};
    uint8_t installed{};
    unsigned checks{};
    bool visible{};
    std::string search{};
    std::string launcher{};
    std::string argument{};
    int32_t launch_mode{};
    messages::GameListScreen screen{};
    KingdomsListBox rows{};
    std::unique_ptr<messages::GameDescriptions> table =
        std::make_unique<messages::GameDescriptions>();
    front::FrontendBootState boot{};
    front::FrontendBootHooks menus{};
    messages::PlayerNameHooks player{};
    messages::GameListHooks browser{};
    oa::netgame::WireRules wire{};
    messages::GameList list{screen, *game, boot, menus, options, player, browser, wire};
    KingdomsUi interface{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};

    static Fixture& get(void* ptr) { return *static_cast<Fixture*>(ptr); }

    void attach(KingdomsWindow& window) {
        window.children_begin = 100;
        window.children_end = 100 + child_count * 4;
        window.children_cap = 116;
    }

    explicit Fixture(std::array<std::string, 4> labels = {}) : names(std::move(labels)) {
        for (uint32_t i = 0; i < 4; ++i) {
            if (!names[i].empty())
                children[child_count++] = 21 + i;
            if (i < 3)
                edits[i].window.name = i + 1;
        }
        box.window.name = 4;
        box.window.state_count = 5;
        sender.name = 5;
        auto& store = desktop.store;
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& f = get(p);
            if (ref >= 100 && ref < 116)
                return reinterpret_cast<uint8_t*>(f.children.data()) + (ref - 100);
            if (ref >= 200 && ref < 264)
                return f.text.data() + (ref - 200);
            if (ref >= 21 && ref <= 23)
                return reinterpret_cast<uint8_t*>(&f.edits[ref - 21]);
            if (ref == 24)
                return reinterpret_cast<uint8_t*>(&f.box);
            OA_CHECK(ref == 42);
            return reinterpret_cast<uint8_t*>(&f.sender);
        };
        store.reference_of = [](void* p, const void* ptr) -> oa_ref32 {
            auto& f = get(p);
            for (uint32_t i = 0; i < 3; ++i)
                if (ptr == &f.edits[i].window)
                    return i + 21;
            OA_CHECK(ptr == &f.box.window);
            return 24;
        };
        store.name_text = [](void* p, oa_ref32 name) -> char* {
            auto& f = get(p);
            return name == 5 ? f.clicked.data() : f.names.at(name - 1).data();
        };
        desktop.hooks.context = this;
        desktop.hooks.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            auto& f = get(p);
            const auto& name = f.names.at(ref - 21);
            f.classes += name + " ";
            if (name == "Cancel" || name == "Ok")
                return std::string_view(kind) == "Button";
            return std::string_view(kind) == (ref == 24 ? "CheckBox" : "SingleEdit");
        };
        bind_screens();
        bind_list();
        hooks.context = this;
        hooks.has_iron_plague = [](void* p) {
            ++get(p).checks;
            return get(p).installed;
        };
        hooks.set_edit = [](void* p, KingdomsSingleEdit& edit, const char* value) {
            auto& f = get(p);
            const auto slot = &edit - f.edits;
            f.shown.at(slot) = value;
            f.edit_order += static_cast<char>('1' + slot);
            edit.text_length = static_cast<int32_t>(std::strlen(value));
            edit.caret = edit.visible_end = edit.text_length;
            edit.selection_start = edit.selection_end = edit.visible_start = 0;
        };
        hooks.start_program = [](void* p, int32_t mode, const char* file, const char* arg) {
            auto& f = get(p);
            f.launch_mode = mode;
            f.launcher = file;
            f.argument = arg;
            f.events += 'P';
        };
    }

    void bind_screens() {
        auto& s = screens;
        s.context = this;
        s.construct_dialog = [](void*, KingdomsWindow& w) { w = {}; };
        s.file_size = [](void* p, const char* file) -> uint32_t {
            get(p).path = file;
            return 24;
        };
        s.take_bytes = [](void*, uint32_t) -> oa_ref32 { return 8; };
        s.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        s.make_stream = [](void*, uint32_t) -> oa_ref32 { return 11; };
        s.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        s.prepare_load = [](void*, oa_ref32, int32_t*) {};
        s.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) { get(p).attach(w); };
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        s.finish_stream = [](void*, oa_ref32) {};
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = [](void*, oa_ref32) {};
        s.text_lock = [](void* p) -> oa_ref32 {
            get(p).events += 'L';
            return 77;
        };
        s.text_acquire = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 77);
            get(p).events += 'A';
        };
        s.text_release = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 77);
            get(p).events += 'R';
        };
        s.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
        s.release_caption = [](void*, const char*) {};
        s.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
        s.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        s.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) -> oa_ref32 { return 7; };
        s.parent_enabled = [](void*, const KingdomsWindow&) -> uint8_t { return 1; };
        s.view_size = [](void*) { return front::profiles::ViewSize{640, 480}; };
        s.windows.context = this;
        s.windows.move = [](void* p, KingdomsWindow& w, int32_t x, int32_t y) {
            ++get(p).moves;
            w.left = x;
            w.top = y;
        };
        s.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        s.apply_cursor = [](void*, oa_ref32) {};
        auto& c = s.cursor;
        c.interface.context = this;
        c.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).interface; };
        c.interface.release = [](void*) {};
        c.context = this;
        c.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        c.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        c.cursor = [](void*, KingdomsUi&) -> int32_t { return 0; };
        c.select = [](void*, oa_ref32) {};
        c.release = [](void*) {};
    }

    void bind_list() {
        screen.rows = 31;
        browser.context = this;
        browser.search = [](void* p, const char* address) {
            get(p).events += 'S';
            get(p).search = address;
        };
        browser.allocate_descriptions = [](void*) -> oa_ref32 { return 10; };
        browser.descriptions = [](void* p, oa_ref32) -> messages::GameDescriptions& {
            return *get(p).table;
        };
        browser.enumerate = [](void*, KingdomsGame&, messages::GameDescriptions&, int32_t) {
            return 0;
        };
        browser.list_box = [](void* p, oa_ref32) -> KingdomsListBox& { return get(p).rows; };
        browser.clear = [](void*, KingdomsListBox& rows) { rows = {}; };
        browser.find = [](void*, KingdomsWindow&, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        hooks.find_list = [](void* p, const char* name, const char* kind) -> messages::GameList* {
            OA_CHECK(std::string_view(name) == "SelectGame");
            OA_CHECK(std::string_view(kind) == "Dialog");
            get(p).events += 'F';
            return get(p).visible ? &get(p).list : nullptr;
        };
        hooks.set_search_address = [](void* p, messages::GameListScreen& target, const char* src) {
            get(p).events += 'T';
            OA_CHECK(&target == &get(p).screen);
            std::snprintf(target.address, sizeof target.address, "%s", src);
        };
    }
};

template <class T, class Sample, class Changes>
T expected_form(const Sample& item, const Changes& changes) {
    T expected{};
    std::memset(static_cast<void*>(&expected), 0xa5, sizeof expected);
    for (const auto& delta : std::span(changes).subspan(item.first_change, item.change_count)) {
        OA_CHECK(delta.buffer == item.in_form.buffer);
        reinterpret_cast<uint8_t*>(&expected)[delta.offset] = delta.value;
    }
    return expected;
}

template <class Form, class Sample, class Calls>
void check_form(
    const Form& actual,
    const Form& expected,
    const Fixture& f,
    const Sample& item,
    const Calls& calls
) {
    auto recorded = std::span(calls).subspan(item.first_call, item.call_count);
    OA_CHECK(recorded.front().arguments[0].buffer == item.in_form.buffer);
    OA_CHECK(recorded.front().result.buffer == item.result.buffer);
    screens::HelpDialog prefix{};
    std::memcpy(static_cast<void*>(&prefix), &actual, sizeof prefix);
    OA_CHECK(prefix.count_when_open == recorded.front().arguments[2].offset);
    OA_CHECK(prefix.place_when_open == recorded.front().arguments[3].offset);
    OA_CHECK(prefix.dismiss_on_close == recorded.front().arguments[4].offset);
    OA_CHECK(f.menu.open_dialogs == 1 && f.menu.counted_dialogs == 1);
    if constexpr (std::is_same_v<Form, front::PasswordDialog>) {
        screens::HelpDialog initial{};
        std::memcpy(static_cast<void*>(&initial), &expected, sizeof initial);
        OA_CHECK(
            std::memcmp(
                prefix.help.enter.block_after_lead, initial.help.enter.block_after_lead, 3
            ) == 0
        );
        OA_CHECK(
            std::memcmp(
                prefix.help.escape.block_after_lead, initial.help.escape.block_after_lead, 3
            ) == 0
        );
    }
    // Screen loading fills the common dialog. Only its method table changes afterwards.
    OA_CHECK(std::memcmp(&actual, &expected, 4) == 0);
    auto got = std::as_bytes(std::span(&actual, 1)).subspan(161);
    auto want = std::as_bytes(std::span(&expected, 1)).subspan(161);
    OA_CHECK(std::memcmp(got.data(), want.data(), got.size()) == 0);
}

void test_prompts() {
    for (const auto& item : battle_password_cases) {
        auto expected = expected_form<BattlePasswordPrompt>(item, battle_password_changes);
        Fixture f(
            {expected.prompt.cancel ? "Cancel" : "",
             "Ok",
             expected.prompt.edit ? "Password" : "",
             ""}
        );
        f.room.tables.battle = expected.prompt.dialog.help.window.calls;
        BattlePasswordPrompt form{};
        std::memset(static_cast<void*>(&form), 0xa5, sizeof form);
        OA_CHECK(
            &net_open_battle_password(form, item.battle, item.first, item.second, f.room) == &form
        );
        check_form(form, expected, f, item, battle_password_calls);
        OA_CHECK(f.path == "guis\\EnterGamePassword.gui");
        OA_CHECK(f.classes == (expected.prompt.cancel ? "Cancel Ok Password " : "Ok "));
    }
    for (const auto& item : room_password_cases) {
        auto expected = expected_form<PasswordPrompt>(item, room_password_changes);
        Fixture f({"Cancel", "Ok", "Password", ""});
        f.room.tables.room = expected.dialog.help.window.calls;
        PasswordPrompt form{};
        std::memset(static_cast<void*>(&form), 0xa5, sizeof form);
        OA_CHECK(&net_open_room_password(form, item.room, item.owner, f.room) == &form);
        check_form(form, expected, f, item, room_password_calls);
        OA_CHECK(f.path == "guis\\EnterGamePassword.gui");
        OA_CHECK(f.classes == "Cancel Ok Password ");
    }
    for (const auto& item : tcp_password_cases) {
        auto expected = expected_form<front::PasswordDialog>(item, tcp_password_changes);
        Fixture f({"", "", expected.edit ? "Password" : "", ""});
        f.room.tables.password = expected.window.calls;
        front::PasswordDialog form{};
        std::memset(static_cast<void*>(&form), 0xa5, sizeof form);
        OA_CHECK(&net_open_tcp_password(form, static_cast<uint16_t>(item.code), f.room) == &form);
        check_form(form, expected, f, item, tcp_password_calls);
        OA_CHECK(f.path == "guis\\EnterGamePassword.gui");
    }
    for (const auto& item : ask_address_cases) {
        auto expected = expected_form<AddressDialog>(item, ask_address_changes);
        Fixture f({"", "", "TCPIPAddress", ""});
        f.room.tables.address = expected.dialog.help.window.calls;
        f.options.set_text("GameOptions", "IPAddress", "127.0.0.1");
        AddressDialog form{};
        OA_CHECK(&net_ask_tcpip_address(form, f.room) == &form);
        check_form(form, expected, f, item, ask_address_calls);
        OA_CHECK(f.path == "guis\\EnterTCPIPAddress.gui");
        OA_CHECK(f.shown[2] == "127.0.0.1");
    }
    for (const auto& item : host_form_cases) {
        auto expected = expected_form<front::HostForm>(item, host_form_changes);
        Fixture f({"PlayerName", "GameName", "GamePassword", expected.side ? "AllowCreon" : ""});
        f.room.tables.host = expected.window.calls;
        front::HostForm form{};
        OA_CHECK(&net_build_host_form(form, f.room) == &form);
        check_form(form, expected, f, item, host_form_calls);
        OA_CHECK(f.moves == 2);
        OA_CHECK(f.path == "guis\\HostGame.gui");
        OA_CHECK(f.edit_order == "123");
        OA_CHECK(
            f.classes == (expected.side ? "PlayerName GameName GamePassword AllowCreon "
                                        : "PlayerName GameName GamePassword ")
        );
    }
}

template <class Sample>
void prepare_address(Fixture& f, AddressDialog& form, const Sample& item) {
    form.edit = 23;
    f.attach(form.dialog.help.window);
    std::memcpy(f.text.data(), item.data_bytes_in, 64);
    f.edits[2].text.characters = 200 + static_cast<uint32_t>(item.edit_chars.offset);
    f.edits[2].text.length = item.edit_length;
    f.edits[2].text.capacity = item.edit_capacity;
}

void test_address() {
    for (const auto& item : address_value_cases) {
        Fixture f;
        AddressDialog form{};
        prepare_address(f, form, item);
        f.options.set_text(
            "GameOptions", "IPAddress", std::string_view(item.name) == "empty" ? "" : item.name
        );
        net_store_game_address(form, item.load != 0, f.room);
        char expected[32]{};
        for (auto change :
             std::span(address_value_changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == address_value_scratch);
            expected[change.offset] = static_cast<char>(change.value);
        }
        const auto calls = std::span(address_value_calls).subspan(item.first_call, item.call_count);
        if (item.load) {
            OA_CHECK(f.edit_order == "3");
            OA_CHECK(f.shown[2] == expected);
            OA_CHECK(std::string_view(f.room.address) == expected);
            OA_CHECK(calls[3].arguments[3].offset == f.edits[2].text_length);
        } else {
            OA_CHECK(f.edit_order.empty());
            OA_CHECK(calls[1].arguments[2].offset == 16);
            OA_CHECK(std::string_view(f.room.address) == "abcdefghijklmno");
            OA_CHECK(f.options.text("GameOptions", "IPAddress") == "abcdefghijklmno");
        }
    }
    for (const auto& item : address_click_cases) {
        Fixture f({"", "", "TCPIPAddress", ""});
        f.clicked = item.name;
        f.visible = true;
        AddressDialog form{};
        prepare_address(f, form, item);
        auto expected = form;
        for (auto change :
             std::span(address_click_changes).subspan(item.first_change, item.change_count))
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        net_store_tcpip_address(form, {0, static_cast<oa_ref32>(item.click_source.offset)}, f.room);
        OA_CHECK(std::memcmp(&form, &expected, sizeof form) == 0);
        auto calls = std::span(address_click_calls).subspan(item.first_call, item.call_count);
        if (calls.back().called == address_click_calls_open) {
            OA_CHECK(f.classes == "TCPIPAddress ");
            OA_CHECK(f.events == "LAFTSLR");
            OA_CHECK(f.search == "abcdefghijklmno");
            OA_CHECK(f.options.text("GameOptions", "IPAddress") == f.search);
        } else {
            OA_CHECK(f.events.empty() && f.classes.empty());
            OA_CHECK(!f.options.text("GameOptions", "IPAddress"));
        }
    }
}

void test_options() {
    for (const auto& item : host_options_cases) {
        Fixture f;
        front::HostForm form{};
        form.player_name = 21;
        form.game_name = 22;
        form.third_line = 23;
        form.side = item.form_side.buffer == host_options_side ? 24 : 0;
        f.box.window.state_index = static_cast<int32_t>(item.side_state);
        std::memcpy(f.text.data(), item.data_bytes_in, 64);
        const auto set_line =
            [&](unsigned slot, HostOptionsRef where, uint32_t length, uint32_t capacity) {
                auto& text = f.edits[slot].text;
                text.characters = 200 + static_cast<uint32_t>(where.offset);
                text.length = length;
                text.capacity = capacity;
            };
        set_line(0, item.player_chars, item.player_length, item.player_capacity);
        set_line(1, item.game_chars, item.game_length, item.game_capacity);
        set_line(2, item.password_chars, item.password_length, item.password_capacity);
        f.room.launch = {item.mode, "Sue", "Axe", "J"};
        const std::string_view name(item.name);
        if (item.load) {
            for (auto key : {"PlayerName", "GameName", "GamePassword"})
                f.options.set_text("GameOptions", key, "Lane");
            if (name != "checked")
                f.options.set_flag("GameOptions", "AllowCreon", false);
        }
        unsigned checks = 0;
        auto state = static_cast<int32_t>(item.side_state);
        std::string order;
        const auto calls = std::span(host_options_calls).subspan(item.first_call, item.call_count);
        for (auto call : calls) {
            if (call.called == host_options_calls_available) {
                f.installed = static_cast<uint8_t>(call.result.offset);
                ++checks;
            } else if (call.called == host_options_calls_state)
                state = static_cast<int32_t>(call.arguments[1].offset);
            else if (call.called == host_options_calls_display)
                order += static_cast<char>('0' + call.arguments[0].buffer);
            else if (call.called == host_options_calls_copy)
                OA_CHECK(call.arguments[2].offset == 16);
        }
        net_read_hosted_options(form, item.load != 0, f.room);
        OA_CHECK(f.edit_order == order);
        OA_CHECK(f.checks == checks);
        OA_CHECK(f.box.window.state_index == state);
        if (item.load) {
            if (name == "launch") {
                OA_CHECK(f.shown[0] == "Sue");
                OA_CHECK(f.shown[1] == "Axe");
                OA_CHECK(f.shown[2] == "J");
            } else {
                OA_CHECK(f.shown[0] == "Lane" && f.shown[1] == "Lane" && f.shown[2] == "Lane");
            }
            char scratch[32]{};
            for (const auto& line : f.shown)
                std::memcpy(scratch, line.c_str(), line.size() + 1);
            char expected[32]{};
            for (auto change :
                 std::span(host_options_changes).subspan(item.first_change, item.change_count)) {
                OA_CHECK(change.buffer == host_options_scratch);
                expected[change.offset] = static_cast<char>(change.value);
            }
            OA_CHECK(std::memcmp(scratch, expected, sizeof scratch) == 0);
        } else {
            OA_CHECK(f.options.text("GameOptions", "PlayerName") == "abcdefghijklmno");
            OA_CHECK(f.options.text("GameOptions", "GameName") == "ABCDEFGHIJKLMNO");
            OA_CHECK(f.options.text("GameOptions", "GamePassword") == "012345678901234");
            const auto allowed = f.options.stored_dword("GameOptions", "AllowCreon");
            if (name == "save unavailable")
                OA_CHECK(!allowed);
            else
                OA_CHECK(allowed == (name == "save checked" ? 1u : 0u));
        }
    }
}

void test_selection() {
    for (const auto& item : select_game_cases) {
        Fixture f;
        const auto calls = std::span(select_game_calls).subspan(item.first_call, item.call_count);
        f.visible = calls[2].result.buffer == select_game_screen;
        std::memcpy(f.room.address, "127.0.0.1", sizeof("127.0.0.1"));
        net_open_select_game(f.room);
        std::string expected;
        for (auto call : calls)
            expected += "LAFTSR"[call.called];
        OA_CHECK(f.events == expected);
        OA_CHECK(f.search == (f.visible ? "127.0.0.1" : ""));
    }
    for (const auto& item : confirm_game_cases) {
        Fixture f;
        net_confirm_select_game(item.reply, f.room);
        auto calls = std::span(confirm_game_calls).subspan(item.first_call, item.call_count);
        OA_CHECK(f.events == (calls.empty() ? "" : "LAFLR"));
    }
    for (const auto& item : launch_game_cases) {
        Fixture f;
        auto calls = std::span(launch_game_calls).subspan(item.first_call, item.call_count);
        f.visible = calls[0].result.buffer == launch_game_screen;
        front::OptionsHooks exit{};
        static std::string* events{};
        events = &f.events;
        exit.release_clip = []() { *events += 'E'; };
        exit.prepare_exit = [](int32_t, int32_t) {};
        exit.explain = [](const char*) {};
        net_launch_zone_match(item.reply, f.room, exit);
        events = nullptr;
        std::string expected;
        for (auto call : calls)
            expected += "FPE"[call.called];
        OA_CHECK(f.events == expected);
        if (calls.size() > 1) {
            OA_CHECK(f.launch_mode == calls[1].arguments[0].offset);
            OA_CHECK(f.launcher == "mplayer/mplaynow.exe" && f.argument == "mplaynow.exe");
        }
    }
}
} // namespace dialogs

// Each case's name is also its input text.
// clang-format off
// Reference cases, generated: set qmmsqpjzhx, 14 cases. Do not edit by hand.
enum EnumerateSessionBuffer : int8_t { enumerate_session_desc, enumerate_session_session, enumerate_session_rows, enumerate_session_text, enumerate_session_loc, enumerate_session_ctype_data, enumerate_session_num_data, enumerate_session_classes, enumerate_session_thread, enumerate_session_punct, enumerate_session_empty, enumerate_session_digits };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnumerateSessionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EnumerateSessionCase {
    const char* name{};
    EnumerateSessionRef desc_ptr{};
    uint32_t timeout{};
    uint32_t flags{};
    EnumerateSessionRef session_ptr{};
    uint32_t desc_limit{};
    uint32_t desc_guid[4]{};
    uint32_t desc_words[4]{};
    EnumerateSessionRef desc_text{};
    EnumerateSessionRef session_table{};
    uint32_t session_index{};
    uint32_t loc_refcount{};
    EnumerateSessionRef ctype_data_classes{};
    EnumerateSessionRef punct_grouping{};
    EnumerateSessionRef copy_routine{};
    uint32_t lock_state{};
    EnumerateSessionRef locale{};
    EnumerateSessionRef default_locale{};
    EnumerateSessionRef ctype{};
    EnumerateSessionRef numbers{};
    EnumerateSessionRef punctuation{};
    int32_t result{};
    bool lock_state_written{};
    uint32_t lock_state_after{};
    /// Index into enumerate_session_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enumerate_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EnumerateSessionCase enumerate_session_cases[] = {
    {"end of list", {enumerate_session_desc, 0}, 0u, 1u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 0, false, 0, 0, 0, 0, 0},
    {"3 Bob 4 cool 5 chess", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 0, 73, 0, 13},
    {"3 ABC invalid", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 73, 57, 13, 8},
    {"3 ABC 2 c", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 130, 54, 21, 9},
    {"3;stuff foo 1 J 3 def", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 184, 69, 30, 13},
    {"hello", {enumerate_session_desc, 0}, 0u, 2u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 253, 46, 43, 4},
    {"  +5 x y z 0  6 af 012", {enumerate_session_desc, 0}, 0u, 2u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 1u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 299, 74, 47, 13},
    {"17 abcdefghijklmnop 19 ABCDEFGHIJKLMNOP 129 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 373, 378, 60, 13},
    {"8 abc", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 751, 49, 73, 5},
    {"1 A 1 b 7 abc", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 800, 59, 78, 13},
    {"16 abcdefghijklmnop", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 859, 76, 91, 8},
    {"1 X 16 abcdefghijklmnop", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 935, 81, 99, 12},
    {"3 abc 12", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 1016, 52, 111, 9},
    {"2xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxAB 2 cd 3 efg", {enumerate_session_desc, 0}, 0u, 0u, {enumerate_session_session, 0}, 9u, {9u, 81u, 21u, 4195531986u}, {2882533906u, 45638u, 77u, 91u}, {enumerate_session_text, 0}, {enumerate_session_rows, 0}, 0u, 4294967295u, {enumerate_session_classes, 0}, {enumerate_session_empty, 0}, {-1, 196864}, 3u, {enumerate_session_loc, 0}, {enumerate_session_loc, 0}, {enumerate_session_ctype_data, 0}, {enumerate_session_num_data, 0}, {enumerate_session_punct, 0}, 1, false, 0, 1068, 162, 120, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnumerateSessionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EnumerateSessionChange enumerate_session_changes[] = {
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x33},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x42},
    {enumerate_session_rows, 3, 0x6f},
    {enumerate_session_rows, 4, 0x62},
    {enumerate_session_rows, 5, 0x20},
    {enumerate_session_rows, 6, 0x34},
    {enumerate_session_rows, 7, 0x20},
    {enumerate_session_rows, 8, 0x63},
    {enumerate_session_rows, 9, 0x6f},
    {enumerate_session_rows, 10, 0x6f},
    {enumerate_session_rows, 11, 0x6c},
    {enumerate_session_rows, 12, 0x20},
    {enumerate_session_rows, 13, 0x35},
    {enumerate_session_rows, 14, 0x20},
    {enumerate_session_rows, 15, 0x63},
    {enumerate_session_rows, 16, 0x68},
    {enumerate_session_rows, 17, 0x65},
    {enumerate_session_rows, 18, 0x73},
    {enumerate_session_rows, 19, 0x73},
    {enumerate_session_rows, 20, 0x00},
    {enumerate_session_rows, 180, 0x42},
    {enumerate_session_rows, 181, 0x6f},
    {enumerate_session_rows, 182, 0x62},
    {enumerate_session_rows, 183, 0x00},
    {enumerate_session_rows, 196, 0x63},
    {enumerate_session_rows, 197, 0x6f},
    {enumerate_session_rows, 198, 0x6f},
    {enumerate_session_rows, 199, 0x6c},
    {enumerate_session_rows, 200, 0x00},
    {enumerate_session_rows, 212, 0x63},
    {enumerate_session_rows, 213, 0x68},
    {enumerate_session_rows, 214, 0x65},
    {enumerate_session_rows, 215, 0x73},
    {enumerate_session_rows, 216, 0x73},
    {enumerate_session_rows, 217, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x33},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x41},
    {enumerate_session_rows, 3, 0x42},
    {enumerate_session_rows, 4, 0x43},
    {enumerate_session_rows, 5, 0x20},
    {enumerate_session_rows, 6, 0x69},
    {enumerate_session_rows, 7, 0x6e},
    {enumerate_session_rows, 8, 0x76},
    {enumerate_session_rows, 9, 0x61},
    {enumerate_session_rows, 10, 0x6c},
    {enumerate_session_rows, 11, 0x69},
    {enumerate_session_rows, 12, 0x64},
    {enumerate_session_rows, 13, 0x00},
    {enumerate_session_rows, 180, 0x41},
    {enumerate_session_rows, 181, 0x42},
    {enumerate_session_rows, 182, 0x43},
    {enumerate_session_rows, 183, 0x00},
    {enumerate_session_rows, 199, 0x00},
    {enumerate_session_rows, 215, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x33},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x41},
    {enumerate_session_rows, 3, 0x42},
    {enumerate_session_rows, 4, 0x43},
    {enumerate_session_rows, 5, 0x20},
    {enumerate_session_rows, 6, 0x32},
    {enumerate_session_rows, 7, 0x20},
    {enumerate_session_rows, 8, 0x63},
    {enumerate_session_rows, 9, 0x00},
    {enumerate_session_rows, 180, 0x41},
    {enumerate_session_rows, 181, 0x42},
    {enumerate_session_rows, 182, 0x43},
    {enumerate_session_rows, 183, 0x00},
    {enumerate_session_rows, 196, 0x63},
    {enumerate_session_rows, 198, 0x00},
    {enumerate_session_rows, 214, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x33},
    {enumerate_session_rows, 1, 0x3b},
    {enumerate_session_rows, 2, 0x73},
    {enumerate_session_rows, 3, 0x74},
    {enumerate_session_rows, 4, 0x75},
    {enumerate_session_rows, 5, 0x66},
    {enumerate_session_rows, 6, 0x66},
    {enumerate_session_rows, 7, 0x20},
    {enumerate_session_rows, 8, 0x66},
    {enumerate_session_rows, 9, 0x6f},
    {enumerate_session_rows, 10, 0x6f},
    {enumerate_session_rows, 11, 0x20},
    {enumerate_session_rows, 12, 0x31},
    {enumerate_session_rows, 13, 0x20},
    {enumerate_session_rows, 14, 0x4a},
    {enumerate_session_rows, 15, 0x20},
    {enumerate_session_rows, 16, 0x33},
    {enumerate_session_rows, 17, 0x20},
    {enumerate_session_rows, 18, 0x64},
    {enumerate_session_rows, 19, 0x65},
    {enumerate_session_rows, 20, 0x66},
    {enumerate_session_rows, 21, 0x00},
    {enumerate_session_rows, 180, 0x66},
    {enumerate_session_rows, 181, 0x6f},
    {enumerate_session_rows, 182, 0x6f},
    {enumerate_session_rows, 183, 0x00},
    {enumerate_session_rows, 196, 0x4a},
    {enumerate_session_rows, 197, 0x00},
    {enumerate_session_rows, 212, 0x64},
    {enumerate_session_rows, 213, 0x65},
    {enumerate_session_rows, 214, 0x66},
    {enumerate_session_rows, 215, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x68},
    {enumerate_session_rows, 1, 0x65},
    {enumerate_session_rows, 2, 0x6c},
    {enumerate_session_rows, 3, 0x6c},
    {enumerate_session_rows, 4, 0x6f},
    {enumerate_session_rows, 5, 0x00},
    {enumerate_session_rows, 182, 0x00},
    {enumerate_session_rows, 198, 0x00},
    {enumerate_session_rows, 214, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x02},
    {enumerate_session_rows, 392, 0x20},
    {enumerate_session_rows, 393, 0x20},
    {enumerate_session_rows, 394, 0x2b},
    {enumerate_session_rows, 395, 0x35},
    {enumerate_session_rows, 396, 0x20},
    {enumerate_session_rows, 397, 0x78},
    {enumerate_session_rows, 398, 0x20},
    {enumerate_session_rows, 399, 0x79},
    {enumerate_session_rows, 400, 0x20},
    {enumerate_session_rows, 401, 0x7a},
    {enumerate_session_rows, 402, 0x20},
    {enumerate_session_rows, 403, 0x30},
    {enumerate_session_rows, 404, 0x20},
    {enumerate_session_rows, 405, 0x20},
    {enumerate_session_rows, 406, 0x36},
    {enumerate_session_rows, 407, 0x20},
    {enumerate_session_rows, 408, 0x61},
    {enumerate_session_rows, 409, 0x66},
    {enumerate_session_rows, 410, 0x20},
    {enumerate_session_rows, 411, 0x30},
    {enumerate_session_rows, 412, 0x31},
    {enumerate_session_rows, 413, 0x32},
    {enumerate_session_rows, 414, 0x00},
    {enumerate_session_rows, 572, 0x78},
    {enumerate_session_rows, 573, 0x20},
    {enumerate_session_rows, 574, 0x79},
    {enumerate_session_rows, 575, 0x20},
    {enumerate_session_rows, 576, 0x7a},
    {enumerate_session_rows, 577, 0x00},
    {enumerate_session_rows, 588, 0x00},
    {enumerate_session_rows, 604, 0x61},
    {enumerate_session_rows, 605, 0x66},
    {enumerate_session_rows, 606, 0x20},
    {enumerate_session_rows, 607, 0x30},
    {enumerate_session_rows, 608, 0x31},
    {enumerate_session_rows, 609, 0x32},
    {enumerate_session_rows, 610, 0x00},
    {enumerate_session_rows, 736, 0x12},
    {enumerate_session_rows, 737, 0xfa},
    {enumerate_session_rows, 738, 0xcf},
    {enumerate_session_rows, 739, 0xab},
    {enumerate_session_rows, 740, 0x46},
    {enumerate_session_rows, 741, 0xb2},
    {enumerate_session_rows, 742, 0x00},
    {enumerate_session_rows, 743, 0x00},
    {enumerate_session_rows, 744, 0x4d},
    {enumerate_session_rows, 745, 0x00},
    {enumerate_session_rows, 746, 0x00},
    {enumerate_session_rows, 747, 0x00},
    {enumerate_session_rows, 748, 0x5b},
    {enumerate_session_rows, 749, 0x00},
    {enumerate_session_rows, 750, 0x00},
    {enumerate_session_rows, 751, 0x00},
    {enumerate_session_rows, 752, 0x09},
    {enumerate_session_rows, 753, 0x00},
    {enumerate_session_rows, 754, 0x00},
    {enumerate_session_rows, 755, 0x00},
    {enumerate_session_rows, 756, 0x09},
    {enumerate_session_rows, 757, 0x00},
    {enumerate_session_rows, 758, 0x00},
    {enumerate_session_rows, 759, 0x00},
    {enumerate_session_rows, 760, 0x51},
    {enumerate_session_rows, 761, 0x00},
    {enumerate_session_rows, 762, 0x00},
    {enumerate_session_rows, 763, 0x00},
    {enumerate_session_rows, 764, 0x15},
    {enumerate_session_rows, 765, 0x00},
    {enumerate_session_rows, 766, 0x00},
    {enumerate_session_rows, 767, 0x00},
    {enumerate_session_rows, 768, 0xd2},
    {enumerate_session_rows, 769, 0xbc},
    {enumerate_session_rows, 770, 0x12},
    {enumerate_session_rows, 771, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x31},
    {enumerate_session_rows, 1, 0x37},
    {enumerate_session_rows, 2, 0x20},
    {enumerate_session_rows, 3, 0x61},
    {enumerate_session_rows, 4, 0x62},
    {enumerate_session_rows, 5, 0x63},
    {enumerate_session_rows, 6, 0x64},
    {enumerate_session_rows, 7, 0x65},
    {enumerate_session_rows, 8, 0x66},
    {enumerate_session_rows, 9, 0x67},
    {enumerate_session_rows, 10, 0x68},
    {enumerate_session_rows, 11, 0x69},
    {enumerate_session_rows, 12, 0x6a},
    {enumerate_session_rows, 13, 0x6b},
    {enumerate_session_rows, 14, 0x6c},
    {enumerate_session_rows, 15, 0x6d},
    {enumerate_session_rows, 16, 0x6e},
    {enumerate_session_rows, 17, 0x6f},
    {enumerate_session_rows, 18, 0x70},
    {enumerate_session_rows, 19, 0x20},
    {enumerate_session_rows, 20, 0x31},
    {enumerate_session_rows, 21, 0x39},
    {enumerate_session_rows, 22, 0x20},
    {enumerate_session_rows, 23, 0x41},
    {enumerate_session_rows, 24, 0x42},
    {enumerate_session_rows, 25, 0x43},
    {enumerate_session_rows, 26, 0x44},
    {enumerate_session_rows, 27, 0x45},
    {enumerate_session_rows, 28, 0x46},
    {enumerate_session_rows, 29, 0x47},
    {enumerate_session_rows, 30, 0x48},
    {enumerate_session_rows, 31, 0x49},
    {enumerate_session_rows, 32, 0x4a},
    {enumerate_session_rows, 33, 0x4b},
    {enumerate_session_rows, 34, 0x4c},
    {enumerate_session_rows, 35, 0x4d},
    {enumerate_session_rows, 36, 0x4e},
    {enumerate_session_rows, 37, 0x4f},
    {enumerate_session_rows, 38, 0x50},
    {enumerate_session_rows, 39, 0x20},
    {enumerate_session_rows, 40, 0x31},
    {enumerate_session_rows, 41, 0x32},
    {enumerate_session_rows, 42, 0x39},
    {enumerate_session_rows, 43, 0x20},
    {enumerate_session_rows, 44, 0x78},
    {enumerate_session_rows, 45, 0x78},
    {enumerate_session_rows, 46, 0x78},
    {enumerate_session_rows, 47, 0x78},
    {enumerate_session_rows, 48, 0x78},
    {enumerate_session_rows, 49, 0x78},
    {enumerate_session_rows, 50, 0x78},
    {enumerate_session_rows, 51, 0x78},
    {enumerate_session_rows, 52, 0x78},
    {enumerate_session_rows, 53, 0x78},
    {enumerate_session_rows, 54, 0x78},
    {enumerate_session_rows, 55, 0x78},
    {enumerate_session_rows, 56, 0x78},
    {enumerate_session_rows, 57, 0x78},
    {enumerate_session_rows, 58, 0x78},
    {enumerate_session_rows, 59, 0x78},
    {enumerate_session_rows, 60, 0x78},
    {enumerate_session_rows, 61, 0x78},
    {enumerate_session_rows, 62, 0x78},
    {enumerate_session_rows, 63, 0x78},
    {enumerate_session_rows, 64, 0x78},
    {enumerate_session_rows, 65, 0x78},
    {enumerate_session_rows, 66, 0x78},
    {enumerate_session_rows, 67, 0x78},
    {enumerate_session_rows, 68, 0x78},
    {enumerate_session_rows, 69, 0x78},
    {enumerate_session_rows, 70, 0x78},
    {enumerate_session_rows, 71, 0x78},
    {enumerate_session_rows, 72, 0x78},
    {enumerate_session_rows, 73, 0x78},
    {enumerate_session_rows, 74, 0x78},
    {enumerate_session_rows, 75, 0x78},
    {enumerate_session_rows, 76, 0x78},
    {enumerate_session_rows, 77, 0x78},
    {enumerate_session_rows, 78, 0x78},
    {enumerate_session_rows, 79, 0x78},
    {enumerate_session_rows, 80, 0x78},
    {enumerate_session_rows, 81, 0x78},
    {enumerate_session_rows, 82, 0x78},
    {enumerate_session_rows, 83, 0x78},
    {enumerate_session_rows, 84, 0x78},
    {enumerate_session_rows, 85, 0x78},
    {enumerate_session_rows, 86, 0x78},
    {enumerate_session_rows, 87, 0x78},
    {enumerate_session_rows, 88, 0x78},
    {enumerate_session_rows, 89, 0x78},
    {enumerate_session_rows, 90, 0x78},
    {enumerate_session_rows, 91, 0x78},
    {enumerate_session_rows, 92, 0x78},
    {enumerate_session_rows, 93, 0x78},
    {enumerate_session_rows, 94, 0x78},
    {enumerate_session_rows, 95, 0x78},
    {enumerate_session_rows, 96, 0x78},
    {enumerate_session_rows, 97, 0x78},
    {enumerate_session_rows, 98, 0x78},
    {enumerate_session_rows, 99, 0x78},
    {enumerate_session_rows, 100, 0x78},
    {enumerate_session_rows, 101, 0x78},
    {enumerate_session_rows, 102, 0x78},
    {enumerate_session_rows, 103, 0x78},
    {enumerate_session_rows, 104, 0x78},
    {enumerate_session_rows, 105, 0x78},
    {enumerate_session_rows, 106, 0x78},
    {enumerate_session_rows, 107, 0x78},
    {enumerate_session_rows, 108, 0x78},
    {enumerate_session_rows, 109, 0x78},
    {enumerate_session_rows, 110, 0x78},
    {enumerate_session_rows, 111, 0x78},
    {enumerate_session_rows, 112, 0x78},
    {enumerate_session_rows, 113, 0x78},
    {enumerate_session_rows, 114, 0x78},
    {enumerate_session_rows, 115, 0x78},
    {enumerate_session_rows, 116, 0x78},
    {enumerate_session_rows, 117, 0x78},
    {enumerate_session_rows, 118, 0x78},
    {enumerate_session_rows, 119, 0x78},
    {enumerate_session_rows, 120, 0x78},
    {enumerate_session_rows, 121, 0x78},
    {enumerate_session_rows, 122, 0x78},
    {enumerate_session_rows, 123, 0x78},
    {enumerate_session_rows, 124, 0x78},
    {enumerate_session_rows, 125, 0x78},
    {enumerate_session_rows, 126, 0x78},
    {enumerate_session_rows, 127, 0x78},
    {enumerate_session_rows, 128, 0x78},
    {enumerate_session_rows, 129, 0x78},
    {enumerate_session_rows, 130, 0x78},
    {enumerate_session_rows, 131, 0x78},
    {enumerate_session_rows, 132, 0x78},
    {enumerate_session_rows, 133, 0x78},
    {enumerate_session_rows, 134, 0x78},
    {enumerate_session_rows, 135, 0x78},
    {enumerate_session_rows, 136, 0x78},
    {enumerate_session_rows, 137, 0x78},
    {enumerate_session_rows, 138, 0x78},
    {enumerate_session_rows, 139, 0x78},
    {enumerate_session_rows, 140, 0x78},
    {enumerate_session_rows, 141, 0x78},
    {enumerate_session_rows, 142, 0x78},
    {enumerate_session_rows, 143, 0x78},
    {enumerate_session_rows, 144, 0x78},
    {enumerate_session_rows, 145, 0x78},
    {enumerate_session_rows, 146, 0x78},
    {enumerate_session_rows, 147, 0x78},
    {enumerate_session_rows, 148, 0x78},
    {enumerate_session_rows, 149, 0x78},
    {enumerate_session_rows, 150, 0x78},
    {enumerate_session_rows, 151, 0x78},
    {enumerate_session_rows, 152, 0x78},
    {enumerate_session_rows, 153, 0x78},
    {enumerate_session_rows, 154, 0x78},
    {enumerate_session_rows, 155, 0x78},
    {enumerate_session_rows, 156, 0x78},
    {enumerate_session_rows, 157, 0x78},
    {enumerate_session_rows, 158, 0x78},
    {enumerate_session_rows, 159, 0x78},
    {enumerate_session_rows, 160, 0x78},
    {enumerate_session_rows, 161, 0x78},
    {enumerate_session_rows, 162, 0x78},
    {enumerate_session_rows, 163, 0x78},
    {enumerate_session_rows, 164, 0x78},
    {enumerate_session_rows, 165, 0x78},
    {enumerate_session_rows, 166, 0x78},
    {enumerate_session_rows, 167, 0x78},
    {enumerate_session_rows, 168, 0x78},
    {enumerate_session_rows, 169, 0x78},
    {enumerate_session_rows, 170, 0x78},
    {enumerate_session_rows, 171, 0x78},
    {enumerate_session_rows, 172, 0x78},
    {enumerate_session_rows, 173, 0x78},
    {enumerate_session_rows, 174, 0x78},
    {enumerate_session_rows, 175, 0x78},
    {enumerate_session_rows, 176, 0x78},
    {enumerate_session_rows, 177, 0x78},
    {enumerate_session_rows, 178, 0x78},
    {enumerate_session_rows, 179, 0x00},
    {enumerate_session_rows, 180, 0x61},
    {enumerate_session_rows, 181, 0x62},
    {enumerate_session_rows, 182, 0x63},
    {enumerate_session_rows, 183, 0x64},
    {enumerate_session_rows, 184, 0x65},
    {enumerate_session_rows, 185, 0x66},
    {enumerate_session_rows, 186, 0x67},
    {enumerate_session_rows, 187, 0x68},
    {enumerate_session_rows, 188, 0x69},
    {enumerate_session_rows, 189, 0x6a},
    {enumerate_session_rows, 190, 0x6b},
    {enumerate_session_rows, 191, 0x6c},
    {enumerate_session_rows, 192, 0x6d},
    {enumerate_session_rows, 193, 0x6e},
    {enumerate_session_rows, 194, 0x6f},
    {enumerate_session_rows, 195, 0x70},
    {enumerate_session_rows, 196, 0x41},
    {enumerate_session_rows, 197, 0x42},
    {enumerate_session_rows, 198, 0x43},
    {enumerate_session_rows, 199, 0x44},
    {enumerate_session_rows, 200, 0x45},
    {enumerate_session_rows, 201, 0x46},
    {enumerate_session_rows, 202, 0x47},
    {enumerate_session_rows, 203, 0x48},
    {enumerate_session_rows, 204, 0x49},
    {enumerate_session_rows, 205, 0x4a},
    {enumerate_session_rows, 206, 0x4b},
    {enumerate_session_rows, 207, 0x4c},
    {enumerate_session_rows, 208, 0x4d},
    {enumerate_session_rows, 209, 0x4e},
    {enumerate_session_rows, 210, 0x4f},
    {enumerate_session_rows, 211, 0x50},
    {enumerate_session_rows, 212, 0x78},
    {enumerate_session_rows, 213, 0x78},
    {enumerate_session_rows, 214, 0x78},
    {enumerate_session_rows, 215, 0x78},
    {enumerate_session_rows, 216, 0x78},
    {enumerate_session_rows, 217, 0x78},
    {enumerate_session_rows, 218, 0x78},
    {enumerate_session_rows, 219, 0x78},
    {enumerate_session_rows, 220, 0x78},
    {enumerate_session_rows, 221, 0x78},
    {enumerate_session_rows, 222, 0x78},
    {enumerate_session_rows, 223, 0x78},
    {enumerate_session_rows, 224, 0x78},
    {enumerate_session_rows, 225, 0x78},
    {enumerate_session_rows, 226, 0x78},
    {enumerate_session_rows, 227, 0x78},
    {enumerate_session_rows, 228, 0x78},
    {enumerate_session_rows, 229, 0x78},
    {enumerate_session_rows, 230, 0x78},
    {enumerate_session_rows, 231, 0x78},
    {enumerate_session_rows, 232, 0x78},
    {enumerate_session_rows, 233, 0x78},
    {enumerate_session_rows, 234, 0x78},
    {enumerate_session_rows, 235, 0x78},
    {enumerate_session_rows, 236, 0x78},
    {enumerate_session_rows, 237, 0x78},
    {enumerate_session_rows, 238, 0x78},
    {enumerate_session_rows, 239, 0x78},
    {enumerate_session_rows, 240, 0x78},
    {enumerate_session_rows, 241, 0x78},
    {enumerate_session_rows, 242, 0x78},
    {enumerate_session_rows, 243, 0x78},
    {enumerate_session_rows, 244, 0x78},
    {enumerate_session_rows, 245, 0x78},
    {enumerate_session_rows, 246, 0x78},
    {enumerate_session_rows, 247, 0x78},
    {enumerate_session_rows, 248, 0x78},
    {enumerate_session_rows, 249, 0x78},
    {enumerate_session_rows, 250, 0x78},
    {enumerate_session_rows, 251, 0x78},
    {enumerate_session_rows, 252, 0x78},
    {enumerate_session_rows, 253, 0x78},
    {enumerate_session_rows, 254, 0x78},
    {enumerate_session_rows, 255, 0x78},
    {enumerate_session_rows, 256, 0x78},
    {enumerate_session_rows, 257, 0x78},
    {enumerate_session_rows, 258, 0x78},
    {enumerate_session_rows, 259, 0x78},
    {enumerate_session_rows, 260, 0x78},
    {enumerate_session_rows, 261, 0x78},
    {enumerate_session_rows, 262, 0x78},
    {enumerate_session_rows, 263, 0x78},
    {enumerate_session_rows, 264, 0x78},
    {enumerate_session_rows, 265, 0x78},
    {enumerate_session_rows, 266, 0x78},
    {enumerate_session_rows, 267, 0x78},
    {enumerate_session_rows, 268, 0x78},
    {enumerate_session_rows, 269, 0x78},
    {enumerate_session_rows, 270, 0x78},
    {enumerate_session_rows, 271, 0x78},
    {enumerate_session_rows, 272, 0x78},
    {enumerate_session_rows, 273, 0x78},
    {enumerate_session_rows, 274, 0x78},
    {enumerate_session_rows, 275, 0x78},
    {enumerate_session_rows, 276, 0x78},
    {enumerate_session_rows, 277, 0x78},
    {enumerate_session_rows, 278, 0x78},
    {enumerate_session_rows, 279, 0x78},
    {enumerate_session_rows, 280, 0x78},
    {enumerate_session_rows, 281, 0x78},
    {enumerate_session_rows, 282, 0x78},
    {enumerate_session_rows, 283, 0x78},
    {enumerate_session_rows, 284, 0x78},
    {enumerate_session_rows, 285, 0x78},
    {enumerate_session_rows, 286, 0x78},
    {enumerate_session_rows, 287, 0x78},
    {enumerate_session_rows, 288, 0x78},
    {enumerate_session_rows, 289, 0x78},
    {enumerate_session_rows, 290, 0x78},
    {enumerate_session_rows, 291, 0x78},
    {enumerate_session_rows, 292, 0x78},
    {enumerate_session_rows, 293, 0x78},
    {enumerate_session_rows, 294, 0x78},
    {enumerate_session_rows, 295, 0x78},
    {enumerate_session_rows, 296, 0x78},
    {enumerate_session_rows, 297, 0x78},
    {enumerate_session_rows, 298, 0x78},
    {enumerate_session_rows, 299, 0x78},
    {enumerate_session_rows, 300, 0x78},
    {enumerate_session_rows, 301, 0x78},
    {enumerate_session_rows, 302, 0x78},
    {enumerate_session_rows, 303, 0x78},
    {enumerate_session_rows, 304, 0x78},
    {enumerate_session_rows, 305, 0x78},
    {enumerate_session_rows, 306, 0x78},
    {enumerate_session_rows, 307, 0x78},
    {enumerate_session_rows, 308, 0x78},
    {enumerate_session_rows, 309, 0x78},
    {enumerate_session_rows, 310, 0x78},
    {enumerate_session_rows, 311, 0x78},
    {enumerate_session_rows, 312, 0x78},
    {enumerate_session_rows, 313, 0x78},
    {enumerate_session_rows, 314, 0x78},
    {enumerate_session_rows, 315, 0x78},
    {enumerate_session_rows, 316, 0x78},
    {enumerate_session_rows, 317, 0x78},
    {enumerate_session_rows, 318, 0x78},
    {enumerate_session_rows, 319, 0x78},
    {enumerate_session_rows, 320, 0x78},
    {enumerate_session_rows, 321, 0x78},
    {enumerate_session_rows, 322, 0x78},
    {enumerate_session_rows, 323, 0x78},
    {enumerate_session_rows, 324, 0x78},
    {enumerate_session_rows, 325, 0x78},
    {enumerate_session_rows, 326, 0x78},
    {enumerate_session_rows, 327, 0x78},
    {enumerate_session_rows, 328, 0x78},
    {enumerate_session_rows, 329, 0x78},
    {enumerate_session_rows, 330, 0x78},
    {enumerate_session_rows, 331, 0x78},
    {enumerate_session_rows, 332, 0x78},
    {enumerate_session_rows, 333, 0x78},
    {enumerate_session_rows, 334, 0x78},
    {enumerate_session_rows, 335, 0x78},
    {enumerate_session_rows, 336, 0x78},
    {enumerate_session_rows, 337, 0x78},
    {enumerate_session_rows, 338, 0x78},
    {enumerate_session_rows, 339, 0x78},
    {enumerate_session_rows, 340, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x38},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x61},
    {enumerate_session_rows, 3, 0x62},
    {enumerate_session_rows, 4, 0x63},
    {enumerate_session_rows, 5, 0x00},
    {enumerate_session_rows, 180, 0x61},
    {enumerate_session_rows, 181, 0x62},
    {enumerate_session_rows, 182, 0x63},
    {enumerate_session_rows, 188, 0x00},
    {enumerate_session_rows, 204, 0x00},
    {enumerate_session_rows, 220, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x31},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x41},
    {enumerate_session_rows, 3, 0x20},
    {enumerate_session_rows, 4, 0x31},
    {enumerate_session_rows, 5, 0x20},
    {enumerate_session_rows, 6, 0x62},
    {enumerate_session_rows, 7, 0x20},
    {enumerate_session_rows, 8, 0x37},
    {enumerate_session_rows, 9, 0x20},
    {enumerate_session_rows, 10, 0x61},
    {enumerate_session_rows, 11, 0x62},
    {enumerate_session_rows, 12, 0x63},
    {enumerate_session_rows, 13, 0x00},
    {enumerate_session_rows, 180, 0x41},
    {enumerate_session_rows, 181, 0x00},
    {enumerate_session_rows, 196, 0x62},
    {enumerate_session_rows, 197, 0x00},
    {enumerate_session_rows, 212, 0x61},
    {enumerate_session_rows, 213, 0x62},
    {enumerate_session_rows, 214, 0x63},
    {enumerate_session_rows, 219, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x31},
    {enumerate_session_rows, 1, 0x36},
    {enumerate_session_rows, 2, 0x20},
    {enumerate_session_rows, 3, 0x61},
    {enumerate_session_rows, 4, 0x62},
    {enumerate_session_rows, 5, 0x63},
    {enumerate_session_rows, 6, 0x64},
    {enumerate_session_rows, 7, 0x65},
    {enumerate_session_rows, 8, 0x66},
    {enumerate_session_rows, 9, 0x67},
    {enumerate_session_rows, 10, 0x68},
    {enumerate_session_rows, 11, 0x69},
    {enumerate_session_rows, 12, 0x6a},
    {enumerate_session_rows, 13, 0x6b},
    {enumerate_session_rows, 14, 0x6c},
    {enumerate_session_rows, 15, 0x6d},
    {enumerate_session_rows, 16, 0x6e},
    {enumerate_session_rows, 17, 0x6f},
    {enumerate_session_rows, 18, 0x70},
    {enumerate_session_rows, 19, 0x00},
    {enumerate_session_rows, 180, 0x61},
    {enumerate_session_rows, 181, 0x62},
    {enumerate_session_rows, 182, 0x63},
    {enumerate_session_rows, 183, 0x64},
    {enumerate_session_rows, 184, 0x65},
    {enumerate_session_rows, 185, 0x66},
    {enumerate_session_rows, 186, 0x67},
    {enumerate_session_rows, 187, 0x68},
    {enumerate_session_rows, 188, 0x69},
    {enumerate_session_rows, 189, 0x6a},
    {enumerate_session_rows, 190, 0x6b},
    {enumerate_session_rows, 191, 0x6c},
    {enumerate_session_rows, 192, 0x6d},
    {enumerate_session_rows, 193, 0x6e},
    {enumerate_session_rows, 194, 0x6f},
    {enumerate_session_rows, 195, 0x70},
    {enumerate_session_rows, 196, 0x00},
    {enumerate_session_rows, 212, 0x00},
    {enumerate_session_rows, 228, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x31},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x58},
    {enumerate_session_rows, 3, 0x20},
    {enumerate_session_rows, 4, 0x31},
    {enumerate_session_rows, 5, 0x36},
    {enumerate_session_rows, 6, 0x20},
    {enumerate_session_rows, 7, 0x61},
    {enumerate_session_rows, 8, 0x62},
    {enumerate_session_rows, 9, 0x63},
    {enumerate_session_rows, 10, 0x64},
    {enumerate_session_rows, 11, 0x65},
    {enumerate_session_rows, 12, 0x66},
    {enumerate_session_rows, 13, 0x67},
    {enumerate_session_rows, 14, 0x68},
    {enumerate_session_rows, 15, 0x69},
    {enumerate_session_rows, 16, 0x6a},
    {enumerate_session_rows, 17, 0x6b},
    {enumerate_session_rows, 18, 0x6c},
    {enumerate_session_rows, 19, 0x6d},
    {enumerate_session_rows, 20, 0x6e},
    {enumerate_session_rows, 21, 0x6f},
    {enumerate_session_rows, 22, 0x70},
    {enumerate_session_rows, 23, 0x00},
    {enumerate_session_rows, 180, 0x58},
    {enumerate_session_rows, 181, 0x00},
    {enumerate_session_rows, 196, 0x61},
    {enumerate_session_rows, 197, 0x62},
    {enumerate_session_rows, 198, 0x63},
    {enumerate_session_rows, 199, 0x64},
    {enumerate_session_rows, 200, 0x65},
    {enumerate_session_rows, 201, 0x66},
    {enumerate_session_rows, 202, 0x67},
    {enumerate_session_rows, 203, 0x68},
    {enumerate_session_rows, 204, 0x69},
    {enumerate_session_rows, 205, 0x6a},
    {enumerate_session_rows, 206, 0x6b},
    {enumerate_session_rows, 207, 0x6c},
    {enumerate_session_rows, 208, 0x6d},
    {enumerate_session_rows, 209, 0x6e},
    {enumerate_session_rows, 210, 0x6f},
    {enumerate_session_rows, 211, 0x70},
    {enumerate_session_rows, 212, 0x00},
    {enumerate_session_rows, 228, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x33},
    {enumerate_session_rows, 1, 0x20},
    {enumerate_session_rows, 2, 0x61},
    {enumerate_session_rows, 3, 0x62},
    {enumerate_session_rows, 4, 0x63},
    {enumerate_session_rows, 5, 0x20},
    {enumerate_session_rows, 6, 0x31},
    {enumerate_session_rows, 7, 0x32},
    {enumerate_session_rows, 8, 0x00},
    {enumerate_session_rows, 180, 0x61},
    {enumerate_session_rows, 181, 0x62},
    {enumerate_session_rows, 182, 0x63},
    {enumerate_session_rows, 183, 0x00},
    {enumerate_session_rows, 208, 0x00},
    {enumerate_session_rows, 224, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
    {enumerate_session_session, 1416, 0x01},
    {enumerate_session_rows, 0, 0x32},
    {enumerate_session_rows, 1, 0x78},
    {enumerate_session_rows, 2, 0x78},
    {enumerate_session_rows, 3, 0x78},
    {enumerate_session_rows, 4, 0x78},
    {enumerate_session_rows, 5, 0x78},
    {enumerate_session_rows, 6, 0x78},
    {enumerate_session_rows, 7, 0x78},
    {enumerate_session_rows, 8, 0x78},
    {enumerate_session_rows, 9, 0x78},
    {enumerate_session_rows, 10, 0x78},
    {enumerate_session_rows, 11, 0x78},
    {enumerate_session_rows, 12, 0x78},
    {enumerate_session_rows, 13, 0x78},
    {enumerate_session_rows, 14, 0x78},
    {enumerate_session_rows, 15, 0x78},
    {enumerate_session_rows, 16, 0x78},
    {enumerate_session_rows, 17, 0x78},
    {enumerate_session_rows, 18, 0x78},
    {enumerate_session_rows, 19, 0x78},
    {enumerate_session_rows, 20, 0x78},
    {enumerate_session_rows, 21, 0x78},
    {enumerate_session_rows, 22, 0x78},
    {enumerate_session_rows, 23, 0x78},
    {enumerate_session_rows, 24, 0x78},
    {enumerate_session_rows, 25, 0x78},
    {enumerate_session_rows, 26, 0x78},
    {enumerate_session_rows, 27, 0x78},
    {enumerate_session_rows, 28, 0x78},
    {enumerate_session_rows, 29, 0x78},
    {enumerate_session_rows, 30, 0x78},
    {enumerate_session_rows, 31, 0x78},
    {enumerate_session_rows, 32, 0x78},
    {enumerate_session_rows, 33, 0x78},
    {enumerate_session_rows, 34, 0x78},
    {enumerate_session_rows, 35, 0x78},
    {enumerate_session_rows, 36, 0x78},
    {enumerate_session_rows, 37, 0x78},
    {enumerate_session_rows, 38, 0x78},
    {enumerate_session_rows, 39, 0x78},
    {enumerate_session_rows, 40, 0x78},
    {enumerate_session_rows, 41, 0x78},
    {enumerate_session_rows, 42, 0x78},
    {enumerate_session_rows, 43, 0x78},
    {enumerate_session_rows, 44, 0x78},
    {enumerate_session_rows, 45, 0x78},
    {enumerate_session_rows, 46, 0x78},
    {enumerate_session_rows, 47, 0x78},
    {enumerate_session_rows, 48, 0x78},
    {enumerate_session_rows, 49, 0x78},
    {enumerate_session_rows, 50, 0x78},
    {enumerate_session_rows, 51, 0x78},
    {enumerate_session_rows, 52, 0x78},
    {enumerate_session_rows, 53, 0x78},
    {enumerate_session_rows, 54, 0x78},
    {enumerate_session_rows, 55, 0x78},
    {enumerate_session_rows, 56, 0x78},
    {enumerate_session_rows, 57, 0x78},
    {enumerate_session_rows, 58, 0x78},
    {enumerate_session_rows, 59, 0x78},
    {enumerate_session_rows, 60, 0x78},
    {enumerate_session_rows, 61, 0x78},
    {enumerate_session_rows, 62, 0x78},
    {enumerate_session_rows, 63, 0x78},
    {enumerate_session_rows, 64, 0x78},
    {enumerate_session_rows, 65, 0x78},
    {enumerate_session_rows, 66, 0x78},
    {enumerate_session_rows, 67, 0x78},
    {enumerate_session_rows, 68, 0x78},
    {enumerate_session_rows, 69, 0x78},
    {enumerate_session_rows, 70, 0x78},
    {enumerate_session_rows, 71, 0x78},
    {enumerate_session_rows, 72, 0x78},
    {enumerate_session_rows, 73, 0x78},
    {enumerate_session_rows, 74, 0x78},
    {enumerate_session_rows, 75, 0x78},
    {enumerate_session_rows, 76, 0x78},
    {enumerate_session_rows, 77, 0x78},
    {enumerate_session_rows, 78, 0x78},
    {enumerate_session_rows, 79, 0x78},
    {enumerate_session_rows, 80, 0x78},
    {enumerate_session_rows, 81, 0x78},
    {enumerate_session_rows, 82, 0x78},
    {enumerate_session_rows, 83, 0x78},
    {enumerate_session_rows, 84, 0x78},
    {enumerate_session_rows, 85, 0x78},
    {enumerate_session_rows, 86, 0x78},
    {enumerate_session_rows, 87, 0x78},
    {enumerate_session_rows, 88, 0x78},
    {enumerate_session_rows, 89, 0x78},
    {enumerate_session_rows, 90, 0x78},
    {enumerate_session_rows, 91, 0x78},
    {enumerate_session_rows, 92, 0x78},
    {enumerate_session_rows, 93, 0x78},
    {enumerate_session_rows, 94, 0x78},
    {enumerate_session_rows, 95, 0x78},
    {enumerate_session_rows, 96, 0x78},
    {enumerate_session_rows, 97, 0x78},
    {enumerate_session_rows, 98, 0x78},
    {enumerate_session_rows, 99, 0x78},
    {enumerate_session_rows, 100, 0x78},
    {enumerate_session_rows, 101, 0x41},
    {enumerate_session_rows, 102, 0x42},
    {enumerate_session_rows, 103, 0x20},
    {enumerate_session_rows, 104, 0x32},
    {enumerate_session_rows, 105, 0x20},
    {enumerate_session_rows, 106, 0x63},
    {enumerate_session_rows, 107, 0x64},
    {enumerate_session_rows, 108, 0x20},
    {enumerate_session_rows, 109, 0x33},
    {enumerate_session_rows, 110, 0x20},
    {enumerate_session_rows, 111, 0x65},
    {enumerate_session_rows, 112, 0x66},
    {enumerate_session_rows, 113, 0x67},
    {enumerate_session_rows, 114, 0x00},
    {enumerate_session_rows, 180, 0x41},
    {enumerate_session_rows, 181, 0x42},
    {enumerate_session_rows, 182, 0x00},
    {enumerate_session_rows, 196, 0x63},
    {enumerate_session_rows, 197, 0x64},
    {enumerate_session_rows, 198, 0x00},
    {enumerate_session_rows, 212, 0x65},
    {enumerate_session_rows, 213, 0x66},
    {enumerate_session_rows, 214, 0x67},
    {enumerate_session_rows, 215, 0x00},
    {enumerate_session_rows, 344, 0x12},
    {enumerate_session_rows, 345, 0xfa},
    {enumerate_session_rows, 346, 0xcf},
    {enumerate_session_rows, 347, 0xab},
    {enumerate_session_rows, 348, 0x46},
    {enumerate_session_rows, 349, 0xb2},
    {enumerate_session_rows, 350, 0x00},
    {enumerate_session_rows, 351, 0x00},
    {enumerate_session_rows, 352, 0x4d},
    {enumerate_session_rows, 353, 0x00},
    {enumerate_session_rows, 354, 0x00},
    {enumerate_session_rows, 355, 0x00},
    {enumerate_session_rows, 356, 0x5b},
    {enumerate_session_rows, 357, 0x00},
    {enumerate_session_rows, 358, 0x00},
    {enumerate_session_rows, 359, 0x00},
    {enumerate_session_rows, 360, 0x09},
    {enumerate_session_rows, 361, 0x00},
    {enumerate_session_rows, 362, 0x00},
    {enumerate_session_rows, 363, 0x00},
    {enumerate_session_rows, 364, 0x09},
    {enumerate_session_rows, 365, 0x00},
    {enumerate_session_rows, 366, 0x00},
    {enumerate_session_rows, 367, 0x00},
    {enumerate_session_rows, 368, 0x51},
    {enumerate_session_rows, 369, 0x00},
    {enumerate_session_rows, 370, 0x00},
    {enumerate_session_rows, 371, 0x00},
    {enumerate_session_rows, 372, 0x15},
    {enumerate_session_rows, 373, 0x00},
    {enumerate_session_rows, 374, 0x00},
    {enumerate_session_rows, 375, 0x00},
    {enumerate_session_rows, 376, 0xd2},
    {enumerate_session_rows, 377, 0xbc},
    {enumerate_session_rows, 378, 0x12},
    {enumerate_session_rows, 379, 0xfa},
};
enum EnumerateSessionCalled : uint8_t { enumerate_session_calls_copy, enumerate_session_calls_thread_local_data, enumerate_session_calls_alloc, enumerate_session_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnumerateSessionCall {
    EnumerateSessionCalled called{};
    uint8_t argument_count{};
    EnumerateSessionRef arguments[3]{};
    EnumerateSessionRef result{};
};
inline constexpr EnumerateSessionCall enumerate_session_calls[] = {
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 392}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_copy, 3, {{enumerate_session_rows, 0}, {enumerate_session_text, 0}, {-1, 180}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
    {enumerate_session_calls_alloc, 1, {{-1, 33}}, {enumerate_session_digits, 0}},
    {enumerate_session_calls_free, 1, {{enumerate_session_digits, 0}}, {-1, 0}},
    {enumerate_session_calls_thread_local_data, 0, {}, {enumerate_session_thread, 0}},
};
// End of reference cases qmmsqpjzhx.
// clang-format on

void test_enumeration() {
    using oa::kingdoms::KingdomsNetSession;
    using oa::kingdoms::ui::frontend::messages::ListedGame;
    for (const auto& sample : enumerate_session_cases) {
        oa::netgame::SessionDesc description{};
        description.max_players = sample.desc_limit;
        std::memcpy(description.instance_guid, sample.desc_guid, sizeof(sample.desc_guid));
        std::memcpy(description.user, sample.desc_words, sizeof(sample.desc_words));
        description.name_pointer = static_cast<uint32_t>(sample.desc_text.buffer);

        KingdomsNetSession session{};
        session.name_table = static_cast<uint32_t>(sample.session_table.buffer);
        session.name_count = sample.session_index;
        std::array<ListedGame, 2> rows{};
        std::memset(static_cast<void*>(rows.data()), 0xa5, sizeof(rows));
        auto expected_session = session;
        auto expected_rows = rows;
        auto session_bytes = std::as_writable_bytes(std::span(&expected_session, 1));
        auto row_bytes = std::as_writable_bytes(std::span(expected_rows));
        for (const auto& change : std::span(enumerate_session_changes)
                                      .subspan(sample.first_change, sample.change_count)) {
            if (change.buffer == enumerate_session_session)
                session_bytes[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == enumerate_session_rows);
                row_bytes[change.offset] = std::byte{change.value};
            }
        }

        const auto result =
            net_on_enumerate_sessions(session, rows, description, sample.name, sample.flags);
        OA_CHECK(result == sample.result);
        OA_CHECK(std::memcmp(&expected_session, &session, sizeof(session)) == 0);
        OA_CHECK(std::memcmp(rows.data(), expected_rows.data(), sizeof(rows)) == 0);

        // The first call copies the advertised name. The remaining calls
        // are private to the number reader's temporary storage.
        if (sample.call_count != 0) {
            const auto& copy = enumerate_session_calls[sample.first_call];
            OA_CHECK(copy.called == enumerate_session_calls_copy);
            OA_CHECK(copy.arguments[0].buffer == sample.session_table.buffer);
            OA_CHECK(copy.arguments[0].offset == int64_t(sample.session_index) * 392);
            OA_CHECK(copy.arguments[1].buffer == sample.desc_text.buffer);
            OA_CHECK(copy.arguments[2].offset == 180);
        }
    }
}

namespace menu_tests {
using namespace oa::kingdoms;

// Reference cases, generated: set wxgwjqnrzt, 5 cases. Do not edit by hand.
enum OpenMenuBuffer : int8_t { open_menu_menu, open_menu_list, open_menu_nil, open_menu_head };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenMenuRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenMenuCase {
    const char* name{};
    OpenMenuRef self{};
    int32_t mode{};
    uint32_t service{};
    OpenMenuRef current{};
    OpenMenuRef active_tree{};
    OpenMenuRef result{};
    /// Index into open_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenMenuCase open_menu_cases[] = {
    {"skirmish", {open_menu_menu, 0}, 0, 0u, {-1, 0}, {-1, 0}, {open_menu_menu, 0}, 0, 161, 0, 11},
    {"network",
     {open_menu_menu, 0},
     2,
     1895825664u,
     {-1, 0},
     {-1, 0},
     {open_menu_menu, 0},
     161,
     56,
     11,
     10},
    {"chat",
     {open_menu_menu, 0},
     1,
     587202562u,
     {-1, 0},
     {-1, 0},
     {open_menu_menu, 0},
     217,
     61,
     21,
     21},
    {"local chat",
     {open_menu_menu, 0},
     0,
     1u,
     {-1, 0},
     {-1, 0},
     {open_menu_menu, 0},
     278,
     57,
     42,
     21},
    {"chat without controls",
     {open_menu_menu, 0},
     1,
     1u,
     {-1, 0},
     {-1, 0},
     {open_menu_menu, 0},
     335,
     55,
     63,
     21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenMenuChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenMenuChange open_menu_changes[] = {
    {open_menu_menu, 0, 0x88},   {open_menu_menu, 1, 0x08},   {open_menu_menu, 2, 0x5f},
    {open_menu_menu, 3, 0x00},   {open_menu_menu, 153, 0x29}, {open_menu_menu, 154, 0x00},
    {open_menu_menu, 155, 0x00}, {open_menu_menu, 156, 0x00}, {open_menu_menu, 157, 0x00},
    {open_menu_menu, 161, 0x00}, {open_menu_menu, 162, 0x00}, {open_menu_menu, 163, 0x00},
    {open_menu_menu, 164, 0x00}, {open_menu_menu, 165, 0x00}, {open_menu_menu, 166, 0x00},
    {open_menu_menu, 167, 0x00}, {open_menu_menu, 168, 0x00}, {open_menu_menu, 169, 0x00},
    {open_menu_menu, 170, 0x00}, {open_menu_menu, 171, 0x00}, {open_menu_menu, 172, 0x00},
    {open_menu_menu, 173, 0x00}, {open_menu_menu, 177, 0x00}, {open_menu_menu, 178, 0x00},
    {open_menu_menu, 179, 0x00}, {open_menu_menu, 180, 0x00}, {open_menu_menu, 181, 0x00},
    {open_menu_menu, 182, 0x00}, {open_menu_menu, 183, 0x00}, {open_menu_menu, 184, 0x00},
    {open_menu_menu, 185, 0x00}, {open_menu_menu, 186, 0x00}, {open_menu_menu, 187, 0x00},
    {open_menu_menu, 188, 0x00}, {open_menu_menu, 190, 0x00}, {open_menu_menu, 191, 0x00},
    {open_menu_menu, 192, 0x00}, {open_menu_menu, 193, 0x00}, {open_menu_menu, 194, 0x00},
    {open_menu_menu, 195, 0x00}, {open_menu_menu, 196, 0x00}, {open_menu_menu, 197, 0x00},
    {open_menu_menu, 198, 0x00}, {open_menu_menu, 199, 0x00}, {open_menu_menu, 200, 0x00},
    {open_menu_menu, 201, 0x00}, {open_menu_menu, 202, 0x00}, {open_menu_menu, 203, 0x00},
    {open_menu_menu, 204, 0x00}, {open_menu_menu, 205, 0x00}, {open_menu_menu, 206, 0x00},
    {open_menu_menu, 207, 0x00}, {open_menu_menu, 208, 0x00}, {open_menu_menu, 209, 0x00},
    {open_menu_menu, 210, 0x00}, {open_menu_menu, 211, 0x00}, {open_menu_menu, 212, 0x00},
    {open_menu_menu, 213, 0x00}, {open_menu_menu, 214, 0x00}, {open_menu_menu, 215, 0x00},
    {open_menu_menu, 216, 0x00}, {open_menu_menu, 217, 0x00}, {open_menu_menu, 218, 0x00},
    {open_menu_menu, 219, 0x00}, {open_menu_menu, 220, 0x00}, {open_menu_menu, 221, 0x00},
    {open_menu_menu, 222, 0x00}, {open_menu_menu, 223, 0x00}, {open_menu_menu, 224, 0x00},
    {open_menu_menu, 225, 0x00}, {open_menu_menu, 226, 0x00}, {open_menu_menu, 227, 0x00},
    {open_menu_menu, 228, 0x00}, {open_menu_menu, 229, 0x00}, {open_menu_menu, 230, 0x00},
    {open_menu_menu, 231, 0x00}, {open_menu_menu, 232, 0x00}, {open_menu_menu, 233, 0x00},
    {open_menu_menu, 234, 0x00}, {open_menu_menu, 235, 0x00}, {open_menu_menu, 236, 0x00},
    {open_menu_menu, 237, 0x00}, {open_menu_menu, 238, 0x00}, {open_menu_menu, 240, 0x00},
    {open_menu_menu, 241, 0x00}, {open_menu_menu, 242, 0x00}, {open_menu_menu, 243, 0x00},
    {open_menu_menu, 244, 0x00}, {open_menu_menu, 245, 0x00}, {open_menu_menu, 246, 0x00},
    {open_menu_menu, 247, 0x38}, {open_menu_menu, 248, 0x38}, {open_menu_menu, 251, 0x00},
    {open_menu_menu, 252, 0x14}, {open_menu_menu, 253, 0x00}, {open_menu_menu, 254, 0x38},
    {open_menu_menu, 255, 0x00}, {open_menu_menu, 256, 0x13}, {open_menu_menu, 257, 0x00},
    {open_menu_menu, 258, 0x38}, {open_menu_menu, 259, 0x00}, {open_menu_menu, 263, 0x00},
    {open_menu_menu, 264, 0x00}, {open_menu_menu, 265, 0x00}, {open_menu_menu, 266, 0x00},
    {open_menu_menu, 284, 0x74}, {open_menu_menu, 285, 0x08}, {open_menu_menu, 286, 0x5f},
    {open_menu_menu, 287, 0x00}, {open_menu_menu, 292, 0x6c}, {open_menu_menu, 293, 0x08},
    {open_menu_menu, 294, 0x5f}, {open_menu_menu, 295, 0x00}, {open_menu_menu, 296, 0x28},
    {open_menu_menu, 297, 0xc4}, {open_menu_menu, 298, 0x5e}, {open_menu_menu, 299, 0x00},
    {open_menu_menu, 376, 0x20}, {open_menu_menu, 377, 0xc4}, {open_menu_menu, 378, 0x5e},
    {open_menu_menu, 379, 0x00}, {open_menu_menu, 412, 0x00}, {open_menu_menu, 413, 0x00},
    {open_menu_menu, 414, 0x00}, {open_menu_menu, 415, 0x00}, {open_menu_menu, 428, 0x00},
    {open_menu_menu, 429, 0x00}, {open_menu_menu, 430, 0x00}, {open_menu_menu, 431, 0x00},
    {open_menu_menu, 432, 0x00}, {open_menu_menu, 433, 0x00}, {open_menu_menu, 434, 0x00},
    {open_menu_menu, 435, 0x00}, {open_menu_nil, 0, 0x00},    {open_menu_nil, 1, 0x00},
    {open_menu_nil, 2, 0x00},    {open_menu_nil, 3, 0x00},    {open_menu_nil, 4, 0x00},
    {open_menu_nil, 5, 0x00},    {open_menu_nil, 6, 0x00},    {open_menu_nil, 7, 0x00},
    {open_menu_nil, 8, 0x00},    {open_menu_nil, 9, 0x00},    {open_menu_nil, 10, 0x00},
    {open_menu_nil, 11, 0x00},   {open_menu_nil, 32, 0x01},   {open_menu_nil, 33, 0x01},
    {open_menu_head, 0, 0x00},   {open_menu_head, 1, 0x14},   {open_menu_head, 2, 0x00},
    {open_menu_head, 3, 0x38},   {open_menu_head, 4, 0x00},   {open_menu_head, 5, 0x13},
    {open_menu_head, 6, 0x00},   {open_menu_head, 7, 0x38},   {open_menu_head, 8, 0x00},
    {open_menu_head, 9, 0x14},   {open_menu_head, 10, 0x00},  {open_menu_head, 11, 0x38},
    {open_menu_head, 32, 0x00},  {open_menu_head, 33, 0x00},  {open_menu_menu, 0, 0x88},
    {open_menu_menu, 1, 0x08},   {open_menu_menu, 2, 0x5f},   {open_menu_menu, 153, 0x00},
    {open_menu_menu, 154, 0x00}, {open_menu_menu, 155, 0x00}, {open_menu_menu, 156, 0x00},
    {open_menu_menu, 157, 0x71}, {open_menu_menu, 173, 0x71}, {open_menu_menu, 240, 0x02},
    {open_menu_menu, 247, 0x38}, {open_menu_menu, 248, 0x38}, {open_menu_menu, 252, 0x14},
    {open_menu_menu, 254, 0x38}, {open_menu_menu, 256, 0x13}, {open_menu_menu, 258, 0x38},
    {open_menu_menu, 284, 0x74}, {open_menu_menu, 285, 0x08}, {open_menu_menu, 286, 0x5f},
    {open_menu_menu, 292, 0x6c}, {open_menu_menu, 293, 0x08}, {open_menu_menu, 294, 0x5f},
    {open_menu_menu, 296, 0x28}, {open_menu_menu, 297, 0xc4}, {open_menu_menu, 298, 0x5e},
    {open_menu_menu, 376, 0x20}, {open_menu_menu, 377, 0xc4}, {open_menu_menu, 378, 0x5e},
    {open_menu_nil, 0, 0x00},    {open_menu_nil, 1, 0x00},    {open_menu_nil, 2, 0x00},
    {open_menu_nil, 3, 0x00},    {open_menu_nil, 4, 0x00},    {open_menu_nil, 5, 0x00},
    {open_menu_nil, 6, 0x00},    {open_menu_nil, 7, 0x00},    {open_menu_nil, 8, 0x00},
    {open_menu_nil, 9, 0x00},    {open_menu_nil, 10, 0x00},   {open_menu_nil, 11, 0x00},
    {open_menu_nil, 32, 0x01},   {open_menu_nil, 33, 0x01},   {open_menu_head, 0, 0x00},
    {open_menu_head, 1, 0x14},   {open_menu_head, 2, 0x00},   {open_menu_head, 3, 0x38},
    {open_menu_head, 4, 0x00},   {open_menu_head, 5, 0x13},   {open_menu_head, 6, 0x00},
    {open_menu_head, 7, 0x38},   {open_menu_head, 8, 0x00},   {open_menu_head, 9, 0x14},
    {open_menu_head, 10, 0x00},  {open_menu_head, 11, 0x38},  {open_menu_head, 32, 0x00},
    {open_menu_head, 33, 0x00},  {open_menu_menu, 0, 0x88},   {open_menu_menu, 1, 0x08},
    {open_menu_menu, 2, 0x5f},   {open_menu_menu, 153, 0x29}, {open_menu_menu, 157, 0x23},
    {open_menu_menu, 173, 0x23}, {open_menu_menu, 240, 0x01}, {open_menu_menu, 244, 0x01},
    {open_menu_menu, 247, 0x38}, {open_menu_menu, 248, 0x38}, {open_menu_menu, 252, 0x14},
    {open_menu_menu, 254, 0x38}, {open_menu_menu, 256, 0x13}, {open_menu_menu, 258, 0x38},
    {open_menu_menu, 267, 0x66}, {open_menu_menu, 271, 0x65}, {open_menu_menu, 276, 0x12},
    {open_menu_menu, 278, 0x38}, {open_menu_menu, 279, 0x67}, {open_menu_menu, 283, 0x00},
    {open_menu_menu, 284, 0x74}, {open_menu_menu, 285, 0x08}, {open_menu_menu, 286, 0x5f},
    {open_menu_menu, 292, 0x6c}, {open_menu_menu, 293, 0x08}, {open_menu_menu, 294, 0x5f},
    {open_menu_menu, 296, 0x28}, {open_menu_menu, 297, 0xc4}, {open_menu_menu, 298, 0x5e},
    {open_menu_menu, 376, 0x20}, {open_menu_menu, 377, 0xc4}, {open_menu_menu, 378, 0x5e},
    {open_menu_list, 150, 0x01}, {open_menu_nil, 0, 0x00},    {open_menu_nil, 1, 0x00},
    {open_menu_nil, 2, 0x00},    {open_menu_nil, 3, 0x00},    {open_menu_nil, 4, 0x00},
    {open_menu_nil, 5, 0x00},    {open_menu_nil, 6, 0x00},    {open_menu_nil, 7, 0x00},
    {open_menu_nil, 8, 0x00},    {open_menu_nil, 9, 0x00},    {open_menu_nil, 10, 0x00},
    {open_menu_nil, 11, 0x00},   {open_menu_nil, 32, 0x01},   {open_menu_nil, 33, 0x01},
    {open_menu_head, 0, 0x00},   {open_menu_head, 1, 0x14},   {open_menu_head, 2, 0x00},
    {open_menu_head, 3, 0x38},   {open_menu_head, 4, 0x00},   {open_menu_head, 5, 0x13},
    {open_menu_head, 6, 0x00},   {open_menu_head, 7, 0x38},   {open_menu_head, 8, 0x00},
    {open_menu_head, 9, 0x14},   {open_menu_head, 10, 0x00},  {open_menu_head, 11, 0x38},
    {open_menu_head, 32, 0x00},  {open_menu_head, 33, 0x00},  {open_menu_menu, 0, 0x88},
    {open_menu_menu, 1, 0x08},   {open_menu_menu, 2, 0x5f},   {open_menu_menu, 153, 0x29},
    {open_menu_menu, 244, 0x01}, {open_menu_menu, 247, 0x38}, {open_menu_menu, 248, 0x38},
    {open_menu_menu, 252, 0x14}, {open_menu_menu, 254, 0x38}, {open_menu_menu, 256, 0x13},
    {open_menu_menu, 258, 0x38}, {open_menu_menu, 267, 0x66}, {open_menu_menu, 271, 0x65},
    {open_menu_menu, 276, 0x12}, {open_menu_menu, 278, 0x38}, {open_menu_menu, 279, 0x67},
    {open_menu_menu, 284, 0x74}, {open_menu_menu, 285, 0x08}, {open_menu_menu, 286, 0x5f},
    {open_menu_menu, 292, 0x6c}, {open_menu_menu, 293, 0x08}, {open_menu_menu, 294, 0x5f},
    {open_menu_menu, 296, 0x28}, {open_menu_menu, 297, 0xc4}, {open_menu_menu, 298, 0x5e},
    {open_menu_menu, 376, 0x20}, {open_menu_menu, 377, 0xc4}, {open_menu_menu, 378, 0x5e},
    {open_menu_list, 150, 0x01}, {open_menu_nil, 0, 0x00},    {open_menu_nil, 1, 0x00},
    {open_menu_nil, 2, 0x00},    {open_menu_nil, 3, 0x00},    {open_menu_nil, 4, 0x00},
    {open_menu_nil, 5, 0x00},    {open_menu_nil, 6, 0x00},    {open_menu_nil, 7, 0x00},
    {open_menu_nil, 8, 0x00},    {open_menu_nil, 9, 0x00},    {open_menu_nil, 10, 0x00},
    {open_menu_nil, 11, 0x00},   {open_menu_nil, 32, 0x01},   {open_menu_nil, 33, 0x01},
    {open_menu_head, 0, 0x00},   {open_menu_head, 1, 0x14},   {open_menu_head, 2, 0x00},
    {open_menu_head, 3, 0x38},   {open_menu_head, 4, 0x00},   {open_menu_head, 5, 0x13},
    {open_menu_head, 6, 0x00},   {open_menu_head, 7, 0x38},   {open_menu_head, 8, 0x00},
    {open_menu_head, 9, 0x14},   {open_menu_head, 10, 0x00},  {open_menu_head, 11, 0x38},
    {open_menu_head, 32, 0x00},  {open_menu_head, 33, 0x00},  {open_menu_menu, 0, 0x88},
    {open_menu_menu, 1, 0x08},   {open_menu_menu, 2, 0x5f},   {open_menu_menu, 153, 0x29},
    {open_menu_menu, 240, 0x01}, {open_menu_menu, 244, 0x01}, {open_menu_menu, 247, 0x38},
    {open_menu_menu, 248, 0x38}, {open_menu_menu, 252, 0x14}, {open_menu_menu, 254, 0x38},
    {open_menu_menu, 256, 0x13}, {open_menu_menu, 258, 0x38}, {open_menu_menu, 276, 0x12},
    {open_menu_menu, 278, 0x38}, {open_menu_menu, 284, 0x74}, {open_menu_menu, 285, 0x08},
    {open_menu_menu, 286, 0x5f}, {open_menu_menu, 292, 0x6c}, {open_menu_menu, 293, 0x08},
    {open_menu_menu, 294, 0x5f}, {open_menu_menu, 296, 0x28}, {open_menu_menu, 297, 0xc4},
    {open_menu_menu, 298, 0x5e}, {open_menu_menu, 376, 0x20}, {open_menu_menu, 377, 0xc4},
    {open_menu_menu, 378, 0x5e}, {open_menu_list, 150, 0x01}, {open_menu_nil, 0, 0x00},
    {open_menu_nil, 1, 0x00},    {open_menu_nil, 2, 0x00},    {open_menu_nil, 3, 0x00},
    {open_menu_nil, 4, 0x00},    {open_menu_nil, 5, 0x00},    {open_menu_nil, 6, 0x00},
    {open_menu_nil, 7, 0x00},    {open_menu_nil, 8, 0x00},    {open_menu_nil, 9, 0x00},
    {open_menu_nil, 10, 0x00},   {open_menu_nil, 11, 0x00},   {open_menu_nil, 32, 0x01},
    {open_menu_nil, 33, 0x01},   {open_menu_head, 0, 0x00},   {open_menu_head, 1, 0x14},
    {open_menu_head, 2, 0x00},   {open_menu_head, 3, 0x38},   {open_menu_head, 4, 0x00},
    {open_menu_head, 5, 0x13},   {open_menu_head, 6, 0x00},   {open_menu_head, 7, 0x38},
    {open_menu_head, 8, 0x00},   {open_menu_head, 9, 0x14},   {open_menu_head, 10, 0x00},
    {open_menu_head, 11, 0x38},  {open_menu_head, 32, 0x00},  {open_menu_head, 33, 0x00},
};

enum OpenMenuCalled : uint8_t {
    open_menu_calls_panel,
    open_menu_calls_input,
    open_menu_calls_output,
    open_menu_calls_buffer,
    open_menu_calls_init,
    open_menu_calls_load,
    open_menu_calls_allocate,
    open_menu_calls_strings,
    open_menu_calls_named,
    open_menu_calls_people,
    open_menu_calls_copy,
    open_menu_calls_parent,
    open_menu_calls_selection,
    open_menu_calls_rows,
    open_menu_calls_options
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenMenuCall {
    OpenMenuCalled called{};
    uint8_t argument_count{};
    OpenMenuRef arguments[5]{};
    OpenMenuRef result{};
};

inline constexpr OpenMenuCall open_menu_calls[] = {
    {open_menu_calls_panel, 1, {{open_menu_menu, 0}}, {open_menu_menu, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_nil, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_head, 0}},
    {open_menu_calls_input,
     4,
     {{open_menu_menu, 284}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_output,
     5,
     {{open_menu_menu, 292}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_buffer, 1, {{open_menu_menu, 296}}, {-1, 0}},
    {open_menu_calls_init, 5, {{open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_menu_calls_load, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_menu_calls_allocate, 1, {{-1, 37}}, {-1, 41}},
    {open_menu_calls_strings, 1, {{-1, 41}}, {-1, 41}},
    {open_menu_calls_options, 1, {{open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_panel, 1, {{open_menu_menu, 0}}, {open_menu_menu, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_nil, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_head, 0}},
    {open_menu_calls_input,
     4,
     {{open_menu_menu, 284}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_output,
     5,
     {{open_menu_menu, 292}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_buffer, 1, {{open_menu_menu, 296}}, {-1, 0}},
    {open_menu_calls_init, 5, {{open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_menu_calls_load, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_menu_calls_allocate, 1, {{-1, 37}}, {-1, 0}},
    {open_menu_calls_options, 1, {{open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_panel, 1, {{open_menu_menu, 0}}, {open_menu_menu, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_nil, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_head, 0}},
    {open_menu_calls_input,
     4,
     {{open_menu_menu, 284}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_output,
     5,
     {{open_menu_menu, 292}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_buffer, 1, {{open_menu_menu, 296}}, {-1, 0}},
    {open_menu_calls_init, 5, {{open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_menu_calls_load, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_menu_calls_allocate, 1, {{-1, 37}}, {-1, 41}},
    {open_menu_calls_strings, 1, {{-1, 41}}, {-1, 41}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 101}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 102}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 103}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 0}}, {-1, 104}},
    {open_menu_calls_allocate, 1, {{-1, 173}}, {open_menu_list, 0}},
    {open_menu_calls_people, 2, {{open_menu_list, 0}, {-1, 0}}, {open_menu_list, 0}},
    {open_menu_calls_copy, 2, {{open_menu_list, 0}, {-1, 104}}, {-1, 0}},
    {open_menu_calls_parent, 2, {{open_menu_list, 0}, {open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_selection,
     5,
     {{open_menu_list, 0}, {-1, 80}, {-1, 100}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {open_menu_calls_rows,
     5,
     {{open_menu_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {open_menu_calls_options, 1, {{open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_panel, 1, {{open_menu_menu, 0}}, {open_menu_menu, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_nil, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_head, 0}},
    {open_menu_calls_input,
     4,
     {{open_menu_menu, 284}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_output,
     5,
     {{open_menu_menu, 292}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_buffer, 1, {{open_menu_menu, 296}}, {-1, 0}},
    {open_menu_calls_init, 5, {{open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_menu_calls_load, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_menu_calls_allocate, 1, {{-1, 37}}, {-1, 41}},
    {open_menu_calls_strings, 1, {{-1, 41}}, {-1, 41}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 101}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 102}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 103}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 0}}, {-1, 104}},
    {open_menu_calls_allocate, 1, {{-1, 173}}, {open_menu_list, 0}},
    {open_menu_calls_people, 2, {{open_menu_list, 0}, {-1, 0}}, {open_menu_list, 0}},
    {open_menu_calls_copy, 2, {{open_menu_list, 0}, {-1, 104}}, {-1, 0}},
    {open_menu_calls_parent, 2, {{open_menu_list, 0}, {open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_selection,
     5,
     {{open_menu_list, 0}, {-1, 80}, {-1, 100}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {open_menu_calls_rows,
     5,
     {{open_menu_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {open_menu_calls_options, 1, {{open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_panel, 1, {{open_menu_menu, 0}}, {open_menu_menu, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_nil, 0}},
    {open_menu_calls_allocate, 1, {{-1, 36}}, {open_menu_head, 0}},
    {open_menu_calls_input,
     4,
     {{open_menu_menu, 284}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_output,
     5,
     {{open_menu_menu, 292}, {open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {open_menu_calls_buffer, 1, {{open_menu_menu, 296}}, {-1, 0}},
    {open_menu_calls_init, 5, {{open_menu_menu, 296}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {open_menu_calls_load, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_menu_calls_allocate, 1, {{-1, 37}}, {-1, 41}},
    {open_menu_calls_strings, 1, {{-1, 41}}, {-1, 41}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_menu_calls_named, 3, {{open_menu_menu, 0}, {-3, 0}, {-1, 0}}, {-1, 104}},
    {open_menu_calls_allocate, 1, {{-1, 173}}, {open_menu_list, 0}},
    {open_menu_calls_people, 2, {{open_menu_list, 0}, {-1, 0}}, {open_menu_list, 0}},
    {open_menu_calls_copy, 2, {{open_menu_list, 0}, {-1, 104}}, {-1, 0}},
    {open_menu_calls_parent, 2, {{open_menu_list, 0}, {open_menu_menu, 0}}, {-1, 0}},
    {open_menu_calls_selection,
     5,
     {{open_menu_list, 0}, {-1, 80}, {-1, 100}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {open_menu_calls_rows,
     5,
     {{open_menu_list, 0}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}},
     {-1, 0}},
    {open_menu_calls_options, 1, {{open_menu_menu, 0}}, {-1, 0}},
};
// End of reference cases wxgwjqnrzt.

struct MenuFixture {
    bool out_of_list_storage{};
    BattleRoomMenu menu{};
    BattleMenuState state{};
    KingdomsListBox people{};
    KingdomsWindow controls[4]{};
    oa_ref32 children[5]{101, 102, 103, 104, 0};
    BattleListNode nil{};
    BattleListNode head{};
    BattleRoomMenu expected{};
    BattleListNode expected_nil{};
    BattleListNode expected_head{};
    KingdomsListBox expected_people{};
    uint32_t next_call{};
    uint32_t end_call{};
    std::string path{};

    explicit MenuFixture(const OpenMenuCase& item)
        : next_call(item.first_call), end_call(item.first_call + item.call_count) {
        state.chat << "old";
        const std::string_view name(item.name);
        if (name == "skirmish")
            std::memset(static_cast<void*>(&menu), 0xa5, sizeof menu);
        if (name == "network")
            menu.strings = 0xffffffffu;
        if (name == "chat")
            menu.gathering = 0xff;
        std::memset(static_cast<void*>(&nil), 0xa5, sizeof nil);
        std::memset(static_cast<void*>(&head), 0xa5, sizeof head);
        expected = menu;
        expected_nil = nil;
        expected_head = head;
        uint8_t* buffers[] = {
            reinterpret_cast<uint8_t*>(&expected),
            reinterpret_cast<uint8_t*>(&expected_people),
            reinterpret_cast<uint8_t*>(&expected_nil),
            reinterpret_cast<uint8_t*>(&expected_head)
        };
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto change = open_menu_changes[item.first_change + i];
            buffers[change.buffer][change.offset] = change.value;
        }
        for (uint32_t i = 0; i < 4; ++i)
            controls[i].name = i + 1;
        if (name == "chat without controls")
            children[0] = children[1] = children[2] = 0;
    }

    static MenuFixture& at(void* context) { return *static_cast<MenuFixture*>(context); }

    const OpenMenuCall& next(OpenMenuCalled called) {
        OA_CHECK(next_call < end_call);
        if (next_call >= end_call)
            return open_menu_calls[0];
        const auto& call = open_menu_calls[next_call++];
        OA_CHECK(call.called == called);
        return call;
    }

    ui::frontend::screens::ScreenHooks screen_hooks() {
        ui::frontend::screens::ScreenHooks s{};
        s.context = this;
        s.construct_panel = [](void* p, KingdomsWindow& window) {
            auto& f = at(p);
            OA_CHECK(&window == &f.menu.panel.window);
            OA_CHECK(f.next(open_menu_calls_panel).arguments[0].buffer == open_menu_menu);
            window = {};
        };
        s.take_bytes = [](void* p, uint32_t size) -> oa_ref32 {
            if (size == 4) {
                auto& f = at(p);
                OA_CHECK(f.state.active_lists == &f.menu.lists);
                OA_CHECK(f.state.chat.str().empty());
                OA_CHECK(f.state.chat.good());
                OA_CHECK(f.state.current == nullptr);
                // Input and output share the same empty chat stream.
                const auto& input = f.next(open_menu_calls_input);
                const auto& output = f.next(open_menu_calls_output);
                const auto& buffer = f.next(open_menu_calls_buffer);
                const auto& init = f.next(open_menu_calls_init);
                OA_CHECK(input.arguments[1].offset == buffer.arguments[0].offset);
                OA_CHECK(output.arguments[1].offset == init.arguments[0].offset);
                OA_CHECK(f.next(open_menu_calls_load).arguments[2].offset == 1);
                return 0;
            }
            return 7;
        };
        s.file_size = [](void* p, const char* file) -> uint32_t {
            at(p).path = file;
            return 24;
        };
        s.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        s.make_stream = [](void*, uint32_t) -> oa_ref32 { return 8; };
        s.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        s.prepare_load = [](void*, oa_ref32, int32_t*) {};
        s.load_panel = [](void* p, KingdomsWindow& window, oa_ref32) {
            OA_CHECK(window.calls == at(p).expected.panel.window.calls);
            window.children_begin = 200;
            window.children_end = 216;
            window.children_cap = 220;
        };
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        s.finish_stream = [](void*, oa_ref32) {};
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = [](void*, oa_ref32) {};
        s.text_lock = [](void*) -> oa_ref32 { return 1; };
        s.text_acquire = [](void*, oa_ref32) {};
        s.text_release = [](void*, oa_ref32) {};
        s.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
        s.release_caption = [](void*, const char*) {};
        s.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
        s.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        return s;
    }

    ui::gui::DesktopRecords desktop_records() {
        ui::gui::DesktopRecords desktop{};
        auto& store = desktop.store;
        store.context = this;
        store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_allocate);
            OA_CHECK(size == call.arguments[0].offset);
            if (call.result.buffer == open_menu_nil)
                return f.expected.lists.nil;
            if (call.result.buffer == open_menu_head)
                return f.expected.lists.head;
            OA_CHECK(f.state.current == &f.menu);
            if (call.result.buffer == open_menu_list)
                return f.out_of_list_storage ? 0 : f.expected.people;
            return static_cast<oa_ref32>(call.result.offset);
        };
        store.bytes = [](void* p, oa_ref32 id) -> uint8_t* {
            auto& f = at(p);
            if (id == f.expected.lists.nil)
                return reinterpret_cast<uint8_t*>(&f.nil);
            if (id == f.expected.lists.head)
                return reinterpret_cast<uint8_t*>(&f.head);
            if (id == f.expected.people)
                return reinterpret_cast<uint8_t*>(&f.people);
            if (id >= 200 && id < 220)
                return reinterpret_cast<uint8_t*>(f.children) + (id - 200);
            if (id < 101 || id > 104) {
                std::fputs("Invalid menu control reference\n", stderr);
                std::abort();
            }
            return reinterpret_cast<uint8_t*>(&f.controls[id - 101]);
        };
        store.reference_of = [](void* p, const void* address) -> oa_ref32 {
            auto& f = at(p);
            if (address == &f.menu.lists)
                return (oa_ref32{56} << 24) + 247;
            if (address == &f.menu.panel.window)
                return 23;
            if (address == &f.people.window)
                return f.expected.people;
            for (uint32_t i = 0; i < 4; ++i)
                if (address == &f.controls[i])
                    return i + 101;
            OA_CHECK(false);
            return 0;
        };
        store.name_text = [](void* p, oa_ref32 name) -> char* {
            static char names[][16] = {"UserChat", "slider", "PrivateChat", "PeopleList"};
            if (name == 4) {
                const auto& call = at(p).next(open_menu_calls_named);
                OA_CHECK(call.arguments[2].offset == 0);
                OA_CHECK(call.result.offset == (call.arguments[2].buffer == -3 ? 0 : 104));
            }
            return names[name - 1];
        };
        desktop.hooks.context = this;
        desktop.hooks.is_class = [](void* p, oa_ref32 id, const char* kind) {
            const char* classes[] = {"ListBox", "Slider", "CheckBox"};
            OA_CHECK(id >= 101 && id <= 103);
            const auto& call = at(p).next(open_menu_calls_named);
            OA_CHECK(call.result.offset == id);
            OA_CHECK(call.arguments[2].buffer == -3);
            return id >= 101 && id <= 103 && std::string_view(kind) == classes[id - 101];
        };
        desktop.hooks.desktop_remove = [](void* p, oa_ref32 id) {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_parent);
            OA_CHECK(call.arguments[0].buffer == open_menu_list);
            OA_CHECK(call.arguments[1].buffer == open_menu_menu);
            OA_CHECK(id == f.expected.people);
        };
        return desktop;
    }

    void check_brush(OpenMenuCalled called, KingdomsListBox& list, ui::gui::ListColour colour) {
        const auto& call = next(called);
        OA_CHECK(&list == &people);
        OA_CHECK(list.window.parent == 23);
        OA_CHECK(call.arguments[0].buffer == open_menu_list);
        OA_CHECK(colour.red == call.arguments[1].offset);
        OA_CHECK(colour.green == call.arguments[2].offset);
        OA_CHECK(colour.blue == call.arguments[3].offset);
        OA_CHECK(colour.alpha == call.arguments[4].offset);
    }

    BattleMenuHooks hooks() {
        BattleMenuHooks h{};
        h.context = this;
        h.menu_calls = expected.panel.window.calls;
        h.screens = screen_hooks();
        h.desktop = desktop_records();
        h.init_strings = [](void* p, oa_ref32 storage) {
            const auto& call = at(p).next(open_menu_calls_strings);
            OA_CHECK(storage == call.arguments[0].offset);
            return static_cast<oa_ref32>(call.result.offset);
        };
        h.init_people = [](void* p, oa_ref32 storage, uint8_t mode) {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_people);
            OA_CHECK(storage == f.expected.people);
            OA_CHECK(mode == call.arguments[1].offset);
            f.people.item_limit = 500;
            return storage;
        };
        h.controls.context = this;
        h.controls.type_code = [](void* p, const KingdomsWindow& source) -> int32_t {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_copy);
            OA_CHECK(call.arguments[1].offset == 104);
            OA_CHECK(&source == &f.controls[3]);
            return 1;
        };
        h.controls.write_record = [](void*, const KingdomsWindow&, ui::gui::ControlText& text) {
            ui::gui::append_control_byte(text, 'x');
        };
        h.controls.load_record =
            [](void* p, KingdomsWindow& destination, ui::gui::ControlText& text) {
                OA_CHECK(&destination == &at(p).people.window);
                OA_CHECK(text.bytes[text.position + 1] == 'x');
            };
        h.brushes.context = this;
        h.brushes.set_highlight = [](void* p, KingdomsListBox& list, ui::gui::ListColour colour) {
            at(p).check_brush(open_menu_calls_selection, list, colour);
            list.selected_brush = 4;
        };
        h.brushes.set_focused_highlight =
            [](void* p, KingdomsListBox& list, ui::gui::ListColour colour) {
                at(p).check_brush(open_menu_calls_rows, list, colour);
                list.row_brush = 5;
            };
        h.fill_options = [](void* p, BattleRoomMenu& room, std::iostream& chat) {
            auto& f = at(p);
            OA_CHECK(f.next(open_menu_calls_options).arguments[0].buffer == open_menu_menu);
            OA_CHECK(&room == &f.menu);
            OA_CHECK(f.people.hide_selection == f.expected_people.hide_selection);
            chat << "template";
        };
        return h;
    }
};

void check_menu(const OpenMenuCase& item) {
    MenuFixture f(item);
    auto& result =
        boneyards_open_battlemenumulti(f.menu, item.mode, item.service, f.state, f.hooks());
    OA_CHECK(item.result.buffer == open_menu_menu);
    OA_CHECK(&result == &f.menu);
    OA_CHECK(f.state.current == &f.menu);
    OA_CHECK(f.state.active_lists == &f.menu.lists);
    OA_CHECK(f.state.chat.str() == "template");
    OA_CHECK(f.next_call == f.end_call);
    OA_CHECK(f.menu.panel.window.enabled == 1);
    OA_CHECK(f.menu.panel.window.calls == f.expected.panel.window.calls);
    const std::string_view name(item.name);
    const char* expected_path = name == "network"          ? "guis\\BattleMenuMulti.gui"
                                : name.starts_with("chat") ? "guis\\BYBattleMenuMulti.gui"
                                                           : "guis\\BattleMenuSingle.gui";
    OA_CHECK(f.path == expected_path);
    // Screen loading updates the panel and the chat template has its own
    // stream. Compare the battle fields on both sides of the stream.
    constexpr auto first = offsetof(BattleRoomMenu, strings);
    constexpr auto last = offsetof(BattleRoomMenu, reserved_for_stream);
    OA_CHECK(
        std::memcmp(
            reinterpret_cast<const uint8_t*>(&f.menu) + first,
            reinterpret_cast<const uint8_t*>(&f.expected) + first,
            last - first
        ) == 0
    );
    OA_CHECK(f.menu.selected_player == f.expected.selected_player);
    OA_CHECK(f.menu.private_recipient == f.expected.private_recipient);
    OA_CHECK(std::memcmp(&f.nil, &f.expected_nil, sizeof f.nil) == 0);
    OA_CHECK(std::memcmp(&f.head, &f.expected_head, sizeof f.head) == 0);
    OA_CHECK(f.people.hide_selection == f.expected_people.hide_selection);
    if (f.expected.list_live != 0) {
        OA_CHECK(f.menu.panel.window.children_end == 220);
        OA_CHECK(f.children[4] == f.expected.people);
        OA_CHECK(f.people.selected_brush == 4);
        OA_CHECK(f.people.row_brush == 5);
    } else {
        OA_CHECK(f.menu.panel.window.children_end == 216);
    }
}
} // namespace menu_tests

void test_battle_menu() {
    for (const auto& item : menu_tests::open_menu_cases)
        menu_tests::check_menu(item);
}

// Reference cases, generated: set syzgsvjwtq, 1 case. Do not edit by hand.
enum NetInitSessionDefaultsBuffer : int8_t { net_init_session_defaults_session };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetInitSessionDefaultsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NetInitSessionDefaultsCase {
    const char* name{};
    NetInitSessionDefaultsRef self{};
    uint32_t session_limit{};
    uint32_t session_timeout{};
    /// Index into net_init_session_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr NetInitSessionDefaultsCase net_init_session_defaults_cases[] = {
    {"replace both defaults",
     {net_init_session_defaults_session, 0},
     2779096485u,
     2779096485u,
     0,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetInitSessionDefaultsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NetInitSessionDefaultsChange net_init_session_defaults_changes[] = {
    {net_init_session_defaults_session, 1404, 0x10},
    {net_init_session_defaults_session, 1405, 0x00},
    {net_init_session_defaults_session, 1406, 0x00},
    {net_init_session_defaults_session, 1407, 0x00},
    {net_init_session_defaults_session, 1408, 0xdc},
    {net_init_session_defaults_session, 1409, 0x05},
    {net_init_session_defaults_session, 1410, 0x00},
    {net_init_session_defaults_session, 1411, 0x00},
};

// End of reference cases syzgsvjwtq.
// Reference cases, generated: set pvqgrgxmzp, 2 cases. Do not edit by hand.
enum NetShutdownMultiplayerBuffer : int8_t {
    net_shutdown_multiplayer_session,
    net_shutdown_multiplayer_engine,
    net_shutdown_multiplayer_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetShutdownMultiplayerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NetShutdownMultiplayerCase {
    const char* name{};
    NetShutdownMultiplayerRef self{};
    NetShutdownMultiplayerRef session_connection{};
    NetShutdownMultiplayerRef engine_methods{};
    /// Index into net_shutdown_multiplayer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_shutdown_multiplayer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NetShutdownMultiplayerCase net_shutdown_multiplayer_cases[] = {
    {"hosted",
     {net_shutdown_multiplayer_session, 0},
     {net_shutdown_multiplayer_engine, 0},
     {net_shutdown_multiplayer_methods, 0},
     0,
     2,
     0,
     2},
    {"already closed", {net_shutdown_multiplayer_session, 0}, {-1, 0}, {-1, 0}, 2, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetShutdownMultiplayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NetShutdownMultiplayerChange net_shutdown_multiplayer_changes[] = {
    {net_shutdown_multiplayer_session, 1381, 0x00},
    {net_shutdown_multiplayer_session, 1383, 0x00},
};

enum NetShutdownMultiplayerCalled : uint8_t {
    net_shutdown_multiplayer_calls_close,
    net_shutdown_multiplayer_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetShutdownMultiplayerCall {
    NetShutdownMultiplayerCalled called{};
    uint8_t argument_count{};
    NetShutdownMultiplayerRef arguments[1]{};
    NetShutdownMultiplayerRef result{};
};

inline constexpr NetShutdownMultiplayerCall net_shutdown_multiplayer_calls[] = {
    {net_shutdown_multiplayer_calls_close, 1, {{net_shutdown_multiplayer_engine, 0}}, {-1, 0}},
    {net_shutdown_multiplayer_calls_release, 1, {{net_shutdown_multiplayer_engine, 0}}, {-1, 0}},
};

// End of reference cases pvqgrgxmzp.
// Reference cases, generated: set qskmvhpzvk, 2 cases. Do not edit by hand.
enum NetCreateSessionBuffer : int8_t {
    net_create_session_session,
    net_create_session_text,
    net_create_session_engine,
    net_create_session_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetCreateSessionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NetCreateSessionCase {
    const char* name{};
    NetCreateSessionRef self{};
    NetCreateSessionRef title{};
    uint32_t password{};
    uint32_t word1{};
    uint32_t word2{};
    uint32_t word3{};
    uint32_t word4{};
    NetCreateSessionRef session_connection{};
    uint32_t session_limit{};
    uint8_t session_app[16]{};
    uint8_t text_chars[20]{};
    NetCreateSessionRef engine_methods{};
    uint32_t result{};
    /// Index into net_create_session_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_create_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NetCreateSessionCase net_create_session_cases[] = {
    {"long name",
     {net_create_session_session, 0},
     {net_create_session_text, 0},
     0u,
     83u,
     2002u,
     53u,
     991u,
     {net_create_session_engine, 0},
     16u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {70u, 105u, 114u, 101u, 32u,  97u,  110u, 100u, 32u,  73u,
      99u, 101u, 32u,  115u, 101u, 115u, 115u, 105u, 111u, 110u},
     {net_create_session_methods, 0},
     1u,
     0,
     47,
     0,
     4},
    {"no connection",
     {net_create_session_session, 0},
     {net_create_session_text, 0},
     0u,
     83u,
     2002u,
     53u,
     991u,
     {-1, 0},
     16u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {70u, 105u, 114u, 101u, 32u,  97u,  110u, 100u, 32u,  73u,
      99u, 101u, 32u,  115u, 101u, 115u, 115u, 105u, 111u, 110u},
     {-1, 0},
     0u,
     47,
     0,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetCreateSessionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NetCreateSessionChange net_create_session_changes[] = {
    {net_create_session_session, 0, 0x46},    {net_create_session_session, 1, 0x69},
    {net_create_session_session, 2, 0x72},    {net_create_session_session, 3, 0x65},
    {net_create_session_session, 4, 0x20},    {net_create_session_session, 5, 0x61},
    {net_create_session_session, 6, 0x6e},    {net_create_session_session, 7, 0x64},
    {net_create_session_session, 8, 0x20},    {net_create_session_session, 9, 0x49},
    {net_create_session_session, 10, 0x63},   {net_create_session_session, 11, 0x65},
    {net_create_session_session, 12, 0x20},   {net_create_session_session, 13, 0x73},
    {net_create_session_session, 14, 0x65},   {net_create_session_session, 15, 0x73},
    {net_create_session_session, 16, 0x73},   {net_create_session_session, 17, 0x69},
    {net_create_session_session, 18, 0x6f},   {net_create_session_session, 19, 0x6e},
    {net_create_session_session, 1280, 0x50}, {net_create_session_session, 1284, 0x04},
    {net_create_session_session, 1285, 0x80}, {net_create_session_session, 1304, 0x63},
    {net_create_session_session, 1305, 0x07}, {net_create_session_session, 1306, 0x82},
    {net_create_session_session, 1307, 0xb2}, {net_create_session_session, 1308, 0xf1},
    {net_create_session_session, 1309, 0x1b}, {net_create_session_session, 1310, 0xd2},
    {net_create_session_session, 1311, 0x11}, {net_create_session_session, 1312, 0x94},
    {net_create_session_session, 1313, 0x9a}, {net_create_session_session, 1315, 0x10},
    {net_create_session_session, 1316, 0x4b}, {net_create_session_session, 1317, 0x1f},
    {net_create_session_session, 1318, 0xac}, {net_create_session_session, 1319, 0x10},
    {net_create_session_session, 1320, 0x10}, {net_create_session_session, 1329, 0x16},
    {net_create_session_session, 1331, 0x38}, {net_create_session_session, 1344, 0x53},
    {net_create_session_session, 1348, 0xd2}, {net_create_session_session, 1349, 0x07},
    {net_create_session_session, 1352, 0x35}, {net_create_session_session, 1356, 0xdf},
    {net_create_session_session, 1357, 0x03},
};

enum NetCreateSessionCalled : uint8_t {
    net_create_session_calls_host,
    net_create_session_calls_describe,
    net_create_session_calls_copy_name,
    net_create_session_calls_trace
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetCreateSessionCall {
    NetCreateSessionCalled called{};
    uint8_t argument_count{};
    NetCreateSessionRef arguments[3]{};
    NetCreateSessionRef result{};
};

inline constexpr NetCreateSessionCall net_create_session_calls[] = {
    {net_create_session_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {net_create_session_calls_copy_name,
     3,
     {{net_create_session_session, 0}, {net_create_session_text, 0}, {-1, 180}},
     {net_create_session_session, 0}},
    {net_create_session_calls_host,
     3,
     {{net_create_session_engine, 0}, {net_create_session_session, 1280}, {-1, 2}},
     {-1, 0}},
    {net_create_session_calls_describe,
     3,
     {{net_create_session_engine, 0}, {-1, 0}, {-2, 0}},
     {-1, 0}},
    {net_create_session_calls_trace, 1, {{-3, 0}}, {-1, 0}},
};

// End of reference cases qskmvhpzvk.
// Reference cases, generated: set hmthjpwrmh, 5 cases. Do not edit by hand.
enum NetEnumerateSessionsBuffer : int8_t {
    net_enumerate_sessions_session,
    net_enumerate_sessions_rows,
    net_enumerate_sessions_engine,
    net_enumerate_sessions_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetEnumerateSessionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NetEnumerateSessionsCase {
    const char* name{};
    NetEnumerateSessionsRef self{};
    NetEnumerateSessionsRef destination{};
    uint32_t unused{};
    NetEnumerateSessionsRef session_connection{};
    uint32_t session_count{};
    uint32_t session_timeout{};
    uint8_t session_app[16]{};
    uint8_t session_instance[16]{};
    NetEnumerateSessionsRef engine_methods{};
    uint32_t status{};
    int32_t result{};
    bool status_written{};
    uint32_t status_after{};
    /// Index into net_enumerate_sessions_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_enumerate_sessions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NetEnumerateSessionsCase net_enumerate_sessions_cases[] = {
    {"disconnected",
     {net_enumerate_sessions_session, 0},
     {net_enumerate_sessions_rows, 0},
     0u,
     {-1, 0},
     7u,
     1500u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u},
     {-1, 0},
     0u,
     0,
     false,
     0,
     0,
     1,
     0,
     1},
    {"empty",
     {net_enumerate_sessions_session, 0},
     {net_enumerate_sessions_rows, 0},
     0u,
     {net_enumerate_sessions_engine, 0},
     7u,
     1500u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u},
     {net_enumerate_sessions_methods, 0},
     0u,
     0,
     false,
     0,
     1,
     3,
     1,
     4},
    {"failed",
     {net_enumerate_sessions_session, 0},
     {net_enumerate_sessions_rows, 0},
     0u,
     {net_enumerate_sessions_engine, 0},
     7u,
     1500u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u},
     {net_enumerate_sessions_methods, 0},
     0u,
     -1,
     true,
     2147500037u,
     4,
     3,
     5,
     4},
    {"retry",
     {net_enumerate_sessions_session, 0},
     {net_enumerate_sessions_rows, 0},
     0u,
     {net_enumerate_sessions_engine, 0},
     7u,
     1500u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u},
     {net_enumerate_sessions_methods, 0},
     0u,
     0,
     false,
     0,
     7,
     3,
     9,
     7},
    {"cancel",
     {net_enumerate_sessions_session, 0},
     {net_enumerate_sessions_rows, 0},
     0u,
     {net_enumerate_sessions_engine, 0},
     7u,
     1500u,
     {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u},
     {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u},
     {net_enumerate_sessions_methods, 0},
     0u,
     -1,
     true,
     2289500510u,
     10,
     3,
     16,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetEnumerateSessionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NetEnumerateSessionsChange net_enumerate_sessions_changes[] = {
    {net_enumerate_sessions_session, 1416, 0x00},
    {net_enumerate_sessions_session, 1373, 0x16},
    {net_enumerate_sessions_session, 1375, 0x38},
    {net_enumerate_sessions_session, 1416, 0x00},
    {net_enumerate_sessions_session, 1373, 0x16},
    {net_enumerate_sessions_session, 1375, 0x38},
    {net_enumerate_sessions_session, 1416, 0x00},
    {net_enumerate_sessions_session, 1373, 0x16},
    {net_enumerate_sessions_session, 1375, 0x38},
    {net_enumerate_sessions_session, 1416, 0x00},
    {net_enumerate_sessions_session, 1373, 0x16},
    {net_enumerate_sessions_session, 1375, 0x38},
    {net_enumerate_sessions_session, 1416, 0x00},
};

enum NetEnumerateSessionsCalled : uint8_t {
    net_enumerate_sessions_calls_trace,
    net_enumerate_sessions_calls_enumerate,
    net_enumerate_sessions_calls_peek,
    net_enumerate_sessions_calls_input,
    net_enumerate_sessions_calls_key
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetEnumerateSessionsCall {
    NetEnumerateSessionsCalled called{};
    uint8_t argument_count{};
    NetEnumerateSessionsRef arguments[6]{};
    NetEnumerateSessionsRef result{};
};

inline constexpr NetEnumerateSessionsCall net_enumerate_sessions_calls[] = {
    {net_enumerate_sessions_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_enumerate,
     6,
     {{net_enumerate_sessions_engine, 0},
      {-2, 0},
      {-1, 1500},
      {-3, 0},
      {net_enumerate_sessions_session, 0},
      {-1, 129}},
     {-1, 0}},
    {net_enumerate_sessions_calls_peek, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_input, 0, {}, {-1, 0}},
    {net_enumerate_sessions_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_enumerate,
     6,
     {{net_enumerate_sessions_engine, 0},
      {-2, 0},
      {-1, 1500},
      {-3, 0},
      {net_enumerate_sessions_session, 0},
      {-1, 129}},
     {-1, 2147500037}},
    {net_enumerate_sessions_calls_peek, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_input, 0, {}, {-1, 0}},
    {net_enumerate_sessions_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_enumerate,
     6,
     {{net_enumerate_sessions_engine, 0},
      {-2, 0},
      {-1, 1500},
      {-3, 0},
      {net_enumerate_sessions_session, 0},
      {-1, 129}},
     {-1, 2289500510}},
    {net_enumerate_sessions_calls_peek, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_input, 0, {}, {-1, 0}},
    {net_enumerate_sessions_calls_enumerate,
     6,
     {{net_enumerate_sessions_engine, 0},
      {-2, 0},
      {-1, 1500},
      {-3, 0},
      {net_enumerate_sessions_session, 0},
      {-1, 129}},
     {-1, 0}},
    {net_enumerate_sessions_calls_peek, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_input, 0, {}, {-1, 0}},
    {net_enumerate_sessions_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_enumerate,
     6,
     {{net_enumerate_sessions_engine, 0},
      {-2, 0},
      {-1, 1500},
      {-3, 0},
      {net_enumerate_sessions_session, 0},
      {-1, 129}},
     {-1, 2289500510}},
    {net_enumerate_sessions_calls_peek, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {net_enumerate_sessions_calls_input, 0, {}, {-1, 1}},
    {net_enumerate_sessions_calls_key, 0, {}, {-1, 27}},
};
// End of reference cases hmthjpwrmh.

namespace sessions = oa::netgame::session;
namespace dp = oa::netgame::dplay;

template <class Case, class Change, size_t Count>
oa::kingdoms::KingdomsNetSession expected_session(const Case& tc, const Change (&changes)[Count]) {
    oa::kingdoms::KingdomsNetSession expected{};
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change : std::span(changes).subspan(tc.first_change, tc.change_count)) {
        OA_CHECK(change.buffer == tc.self.buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return expected;
}

void test_session_lifetime() {
    for (const auto& tc : net_init_session_defaults_cases) {
        const auto expected = expected_session(tc, net_init_session_defaults_changes);
        sessions::Session state{};
        state.max_players = tc.session_limit;
        state.enum_timeout_ms = tc.session_timeout;
        sessions::session_init_defaults(&state);
        OA_CHECK(state.max_players == expected.max_players);
        OA_CHECK(state.enum_timeout_ms == expected.enumerate_timeout);
    }

    // Shared shutdown covers the active engine. Other connections and settings remain pending.
    for (const auto& tc : net_shutdown_multiplayer_cases) {
        const auto expected = expected_session(tc, net_shutdown_multiplayer_changes);
        const bool live = tc.session_connection.buffer == net_shutdown_multiplayer_engine;
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, {});
        sessions::Session state{};
        sessions::Backend backend{};
        backend.engine = live ? engine.get() : nullptr;
        sessions::session_init_multiplay(&state, backend, {});
        if (live) {
            OA_CHECK(dp::engine_host(engine.get(), {}, "Darien", nullptr, 0) == dp::result::ok);
            OA_CHECK(engine->state == dp::EngineState::open_host);
        }
        sessions::session_uninit(&state);
        OA_CHECK(state.initialized == (expected.directplay != 0));
        OA_CHECK(engine->state == dp::EngineState::idle);
        for (const auto& call :
             std::span(net_shutdown_multiplayer_calls).subspan(tc.first_call, tc.call_count)) {
            OA_CHECK(call.arguments[0].buffer == tc.session_connection.buffer);
            if (call.called == net_shutdown_multiplayer_calls_close)
                OA_CHECK(engine->system_id == 0);
            else {
                uint32_t size{};
                OA_CHECK(
                    sessions::session_receive(&state, nullptr, &size) ==
                    oa::netgame::transport_result::no_connection
                );
            }
        }
    }
}

void test_host_description() {
    for (const auto& tc : net_create_session_cases) {
        const auto expected = expected_session(tc, net_create_session_changes);
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, {});
        sessions::Session state{};
        sessions::Backend backend{};
        if (tc.session_connection.buffer == net_create_session_engine)
            backend.engine = engine.get();
        sessions::session_init_multiplay(&state, backend, {});
        oa::netgame::WireRules rules{};
        rules.session_flags = OA_KINGDOMS_NET_DESC_FLAGS;
        rules.max_players = tc.session_limit;
        std::memcpy(rules.application_guid.data(), tc.session_app, sizeof tc.session_app);
        sessions::session_use_rules(&state, rules);
        char title[sizeof tc.text_chars + 1]{};
        std::memcpy(title, tc.text_chars, sizeof tc.text_chars);
        const bool hosted = sessions::session_create_game(
            &state, title, nullptr, tc.word1, tc.word2, tc.word3, tc.word4
        );
        OA_CHECK(hosted == (tc.result != 0));
        if (!hosted) {
            OA_CHECK(engine->state == dp::EngineState::idle);
            continue;
        }

        OA_CHECK(engine->state == dp::EngineState::open_host);
        OA_CHECK(state.desc.size == expected.desc_size);
        OA_CHECK(state.desc.flags == expected.desc_flags);
        const auto application = expected.desc_application;
        OA_CHECK(std::memcmp(state.desc.application_guid, &application, sizeof application) == 0);
        OA_CHECK(state.desc.max_players == expected.desc_max_players);
        OA_CHECK(state.desc.user[0] == expected.desc_user1);
        OA_CHECK(state.desc.user[1] == expected.desc_user2);
        OA_CHECK(state.desc.user[2] == expected.desc_user3);
        OA_CHECK(state.desc.user[3] == expected.desc_user4);
        OA_CHECK(std::memcmp(state.desc.instance_guid, engine->desc.instance_guid, 16) == 0);
        const std::string_view published = expected.session_name;
        OA_CHECK(engine->session_name == published);
        // The shared session's local copy is still limited to sixteen characters.
        OA_CHECK(std::string_view(state.session_name) == published.substr(0, 16));
        for (const auto& call :
             std::span(net_create_session_calls).subspan(tc.first_call, tc.call_count)) {
            if (call.called == net_create_session_calls_copy_name)
                OA_CHECK(
                    call.arguments[2].offset == static_cast<int64_t>(sizeof expected.session_name)
                );
        }
        sessions::session_uninit(&state);
    }
}

struct Discovery {
    uint32_t now{};
    bool deliver{};
    dp::Message message{};
};

void test_session_discovery() {
    for (const auto& tc : net_enumerate_sessions_cases) {
        const auto expected = expected_session(tc, net_enumerate_sessions_changes);
        const bool connected = tc.session_connection.buffer == net_enumerate_sessions_engine;
        Discovery discovery{};
        dp::EngineIo io{};
        io.context = &discovery;
        io.send_datagram = [](void* context, const dp::Address&, const uint8_t* data, size_t size) {
            auto& probe = *static_cast<Discovery*>(context);
            OA_CHECK(dp::decode_message(data, size, &probe.message) == dp::ParseError::ok);
            return probe.deliver;
        };
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, io);
        sessions::Backend backend{};
        backend.engine = connected ? engine.get() : nullptr;
        backend.context = &discovery;
        backend.pump = [](void* context, uint32_t wait) {
            static_cast<Discovery*>(context)->now += wait;
        };
        backend.now_ms = [](void* context) { return static_cast<Discovery*>(context)->now; };
        sessions::Session state{};
        dp::Guid app{};
        std::memcpy(app.bytes, tc.session_app, sizeof app.bytes);
        sessions::session_init_multiplay(&state, backend, app);
        state.session_count = tc.session_count;
        state.enum_timeout_ms = tc.session_timeout;
        std::memcpy(state.desc.instance_guid, tc.session_instance, sizeof tc.session_instance);
        const auto calls =
            std::span(net_enumerate_sessions_calls).subspan(tc.first_call, tc.call_count);
        for (const auto& call : calls) {
            if (call.called == net_enumerate_sessions_calls_enumerate)
                discovery.deliver = call.result.offset == 0;
        }
        sessions::GameEntry found{};
        const int32_t count = sessions::session_get_games(&state, &found, 1);
        OA_CHECK(state.session_count == expected.name_count);
        if (!connected) {
            // With no connection the shared API reports an error instead of an empty list.
            OA_CHECK(count == -1 && tc.result == 0);
            continue;
        }
        OA_CHECK(count == tc.result);
        OA_CHECK(discovery.message.command == dp::command::enum_sessions);
        OA_CHECK(
            std::memcmp(
                discovery.message.application.bytes, tc.session_app, sizeof tc.session_app
            ) == 0
        );
        for (const auto& call : calls) {
            if (call.called == net_enumerate_sessions_calls_enumerate) {
                OA_CHECK(discovery.message.flags == call.arguments[5].offset);
                if (discovery.deliver)
                    OA_CHECK(discovery.now == call.arguments[2].offset);
            }
        }
    }
}

void test_shared() {
    test_session_lifetime();
    test_host_description();
    test_session_discovery();
}

constexpr std::string_view k_expected[] = {
    "net_allocate_colour",
    "net_resolve_player_colour",
    "net_release_player_colour",
    "net_create_session",
    "net_create_or_join_lobby_game",
    "net_shutdown_multiplayer",
    "net_enumerate_sessions",
};

void check_listed_names() {
    using oa::kingdoms::netgame::lobby::not_implemented_routines;
    const auto listed = not_implemented_routines();
    OA_CHECK(listed.size() == std::size(k_expected));
    for (std::size_t i = 0; i < listed.size() && i < std::size(k_expected); ++i) {
        std::fwrite(listed[i].data(), 1, listed[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(listed[i] == k_expected[i]);
    }
}

void check_colour_mark() {
    using namespace oa::kingdoms::netgame::lobby;
    OA_CHECK(colour_free_mark == 10);
}

#ifndef _WIN32
template <class Call>
void check_stops(const char* message, Call call) {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            call();
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, message) != nullptr);
}
#endif

} // namespace

int main() {
    dialogs::test_prompts();
    dialogs::test_address();
    dialogs::test_options();
    dialogs::test_selection();
    test_battle_menu();
    test_enumeration();
    test_shared();
    check_listed_names();
    check_colour_mark();
#ifndef _WIN32
    check_stops("not implemented: find game list", [] {
        dialogs::Fixture f;
        f.hooks.find_list = nullptr;
        net_open_select_game(f.room);
    });
    check_stops("Session name table full", [] {
        KingdomsNetSession session{};
        std::array<ui::frontend::messages::ListedGame, 1> rows{};
        session.name_count = 1;
        (void)net_on_enumerate_sessions(session, rows, {}, "", 0);
    });
    check_stops("battle list node", [] {
        const auto& item = menu_tests::open_menu_cases[0];
        menu_tests::MenuFixture f(item);
        auto hooks = f.hooks();
        hooks.desktop.store.allocate = [](void*, uint32_t) -> oa_ref32 { return 0; };
        hooks.desktop.store.bytes = nullptr;
        boneyards_open_battlemenumulti(f.menu, item.mode, item.service, f.state, hooks);
    });
    check_stops("not implemented: people list", [] {
        const auto& item = menu_tests::open_menu_cases[2];
        menu_tests::MenuFixture f(item);
        auto hooks = f.hooks();
        f.out_of_list_storage = true;
        hooks.init_people = nullptr;
        boneyards_open_battlemenumulti(f.menu, item.mode, item.service, f.state, hooks);
    });
#endif
    return oa::test::check_exit_status();
}
