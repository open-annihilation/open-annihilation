// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lobby addresses, traffic samples, packet manager lifetime and channel delivery.
#include "oa/kingdoms/netgame/transport/packets.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/traffic_readout.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::transport;
namespace net = oa::netgame;

// clang-format off
// Reference cases, generated: set pxvmtgxhhx, 26 cases. Do not edit by hand.
enum AddressBuffer : int8_t { address_text, address_runtime };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AddressCase {
    const char* name{};
    AddressRef input{};
    uint8_t result{};
    /// Index into address_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AddressCase address_cases[] = {
    {"empty", {address_text, 0}, 0u, 0, 0},
    {"name", {address_text, 0}, 0u, 0, 1},
    {"1234567890123456x", {address_text, 0}, 0u, 1, 17},
    {"1234567890123456", {address_text, 0}, 1u, 18, 16},
    {"1", {address_text, 0}, 2u, 34, 1},
    {"1.2.3", {address_text, 0}, 2u, 35, 3},
    {"1.2.3.4.5", {address_text, 0}, 2u, 38, 5},
    {".1.2.3", {address_text, 0}, 3u, 43, 3},
    {"1..2.3", {address_text, 0}, 3u, 46, 3},
    {"1234.1.2.3", {address_text, 0}, 3u, 49, 7},
    {"1.2.3.4444", {address_text, 0}, 3u, 56, 7},
    {"1.2.3.", {address_text, 0}, 0u, 63, 5},
    {"1.2.3.4", {address_text, 0}, 0u, 68, 6},
    {"0.2.3.4", {address_text, 0}, 6u, 74, 6},
    {"000.4.5.6", {address_text, 0}, 6u, 80, 8},
    {"001.0.0.0", {address_text, 0}, 0u, 88, 8},
    {"126.2.3.4", {address_text, 0}, 0u, 96, 8},
    {"127.1.2.3", {address_text, 0}, 4u, 104, 8},
    {"128.9.9.9", {address_text, 0}, 0u, 112, 8},
    {"223.999.999.999", {address_text, 0}, 0u, 120, 14},
    {"224.0.1.2", {address_text, 0}, 5u, 134, 8},
    {"225.0.2.3", {address_text, 0}, 5u, 142, 8},
    {"999.0.0.0", {address_text, 0}, 5u, 150, 8},
    {"10.20.30.40", {address_text, 0}, 0u, 158, 10},
    {"1:2:3:4", {address_text, 0}, 0u, 168, 2},
    {"1/2.3.4", {address_text, 0}, 0u, 170, 2},
};
enum AddressCalled : uint8_t { address_calls_digit, address_calls_copy_text, address_calls_thread };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddressCall {
    AddressCalled called{};
    uint8_t argument_count{};
    AddressRef arguments[3]{};
    AddressRef result{};
};
inline constexpr AddressCall address_calls[] = {
    {address_calls_digit, 1, {{-1, 110}}, {-1, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 54}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 55}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 56}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 54}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 120}}, {-1, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 54}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 55}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 56}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 54}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 54}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 54}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 55}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 56}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 53}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 57}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 50}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 51}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 52}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 48}}, {-1, 4}},
    {address_calls_copy_text, 3, {{-2, 0}, {address_text, 0}, {-1, 16}}, {-1, 0}},
    {address_calls_thread, 0, {}, {address_runtime, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 58}}, {-1, 0}},
    {address_calls_digit, 1, {{-1, 49}}, {-1, 4}},
    {address_calls_digit, 1, {{-1, 47}}, {-1, 0}},
};
// End of reference cases pxvmtgxhhx.
// Reference cases, generated: set wtqzwvwpks, 1 case. Do not edit by hand.
enum BuffersBuffer : int8_t { buffers_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuffersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuffersCase {
    BuffersRef self{};
    BuffersRef result{};
    /// Index into buffers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into buffers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuffersCase buffers_cases[] = {
    {{buffers_state, 0}, {buffers_state, 0}, 0, 37, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuffersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BuffersChange buffers_changes[] = {
    {buffers_state, 0, 0x01},
    {buffers_state, 1, 0x00},
    {buffers_state, 2, 0x00},
    {buffers_state, 3, 0x00},
    {buffers_state, 4, 0x00},
    {buffers_state, 5, 0x00},
    {buffers_state, 6, 0x00},
    {buffers_state, 7, 0x00},
    {buffers_state, 8, 0x00},
    {buffers_state, 9, 0x00},
    {buffers_state, 10, 0x00},
    {buffers_state, 11, 0x00},
    {buffers_state, 12, 0x00},
    {buffers_state, 13, 0x00},
    {buffers_state, 14, 0x00},
    {buffers_state, 15, 0x00},
    {buffers_state, 16, 0x02},
    {buffers_state, 17, 0x00},
    {buffers_state, 18, 0x00},
    {buffers_state, 19, 0x00},
    {buffers_state, 20, 0x04},
    {buffers_state, 21, 0x00},
    {buffers_state, 22, 0x00},
    {buffers_state, 23, 0x00},
    {buffers_state, 24, 0x03},
    {buffers_state, 25, 0x00},
    {buffers_state, 26, 0x00},
    {buffers_state, 27, 0x00},
    {buffers_state, 28, 0x00},
    {buffers_state, 29, 0x00},
    {buffers_state, 30, 0x00},
    {buffers_state, 31, 0x00},
    {buffers_state, 32, 0x00},
    {buffers_state, 33, 0x00},
    {buffers_state, 34, 0x00},
    {buffers_state, 35, 0x00},
    {buffers_state, 36, 0x00},
};
enum BuffersCalled : uint8_t { buffers_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuffersCall {
    BuffersCalled called{};
    uint8_t argument_count{};
    BuffersRef arguments[1]{};
    BuffersRef result{};
};
inline constexpr BuffersCall buffers_calls[] = {
    {buffers_calls_allocate, 1, {{-1, 28000}}, {-1, 1}},
    {buffers_calls_allocate, 1, {{-1, 2800}}, {-1, 2}},
    {buffers_calls_allocate, 1, {{-1, 2800}}, {-1, 3}},
    {buffers_calls_allocate, 1, {{-1, 2800}}, {-1, 4}},
};
// End of reference cases wtqzwvwpks.
// Reference cases, generated: set mqwzxzkrxp, 1 case. Do not edit by hand.
enum ChannelBuffer : int8_t { channel_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChannelRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChannelCase {
    ChannelRef self{};
    ChannelRef result{};
    /// Index into channel_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ChannelCase channel_cases[] = {
    {{channel_state, 0}, {channel_state, 0}, 0, 68},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChannelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ChannelChange channel_changes[] = {
    {channel_state, 0, 0xff},
    {channel_state, 1, 0xff},
    {channel_state, 2, 0xff},
    {channel_state, 3, 0xff},
    {channel_state, 4, 0x06},
    {channel_state, 5, 0x00},
    {channel_state, 6, 0x00},
    {channel_state, 7, 0x00},
    {channel_state, 8, 0x00},
    {channel_state, 9, 0x00},
    {channel_state, 10, 0x00},
    {channel_state, 11, 0x00},
    {channel_state, 12, 0x00},
    {channel_state, 13, 0x00},
    {channel_state, 14, 0x00},
    {channel_state, 15, 0x00},
    {channel_state, 16, 0xfe},
    {channel_state, 17, 0xff},
    {channel_state, 18, 0xff},
    {channel_state, 19, 0xff},
    {channel_state, 20, 0xff},
    {channel_state, 21, 0xff},
    {channel_state, 22, 0xff},
    {channel_state, 23, 0xff},
    {channel_state, 24, 0x78},
    {channel_state, 25, 0x00},
    {channel_state, 26, 0x00},
    {channel_state, 27, 0x00},
    {channel_state, 28, 0xff},
    {channel_state, 29, 0xff},
    {channel_state, 30, 0xff},
    {channel_state, 31, 0xff},
    {channel_state, 32, 0x00},
    {channel_state, 33, 0x00},
    {channel_state, 34, 0x00},
    {channel_state, 35, 0x00},
    {channel_state, 36, 0x00},
    {channel_state, 37, 0x00},
    {channel_state, 38, 0x00},
    {channel_state, 39, 0x00},
    {channel_state, 40, 0x00},
    {channel_state, 41, 0x00},
    {channel_state, 42, 0x00},
    {channel_state, 43, 0x00},
    {channel_state, 44, 0x00},
    {channel_state, 45, 0x00},
    {channel_state, 46, 0x00},
    {channel_state, 47, 0x00},
    {channel_state, 48, 0x00},
    {channel_state, 49, 0x00},
    {channel_state, 50, 0x00},
    {channel_state, 51, 0x00},
    {channel_state, 52, 0x00},
    {channel_state, 53, 0x00},
    {channel_state, 54, 0x00},
    {channel_state, 55, 0x00},
    {channel_state, 56, 0x00},
    {channel_state, 57, 0x00},
    {channel_state, 58, 0x00},
    {channel_state, 59, 0x00},
    {channel_state, 60, 0x00},
    {channel_state, 61, 0x00},
    {channel_state, 62, 0x00},
    {channel_state, 63, 0x00},
    {channel_state, 64, 0xff},
    {channel_state, 65, 0xff},
    {channel_state, 66, 0xff},
    {channel_state, 67, 0xff},
};
// End of reference cases mqwzxzkrxp.
// Reference cases, generated: set pgnjkymttm, 1 case. Do not edit by hand.
enum CollectorBuffer : int8_t { collector_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CollectorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CollectorCase {
    CollectorRef self{};
    uint32_t owner{};
    CollectorRef result{};
    /// Index into collector_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into collector_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CollectorCase collector_cases[] = {
    {{collector_state, 0}, 77u, {collector_state, 0}, 0, 52, 0, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CollectorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CollectorChange collector_changes[] = {
    {collector_state, 0, 0x10},
    {collector_state, 1, 0x2c},
    {collector_state, 2, 0xf0},
    {collector_state, 3, 0x00},
    {collector_state, 4, 0x00},
    {collector_state, 5, 0x00},
    {collector_state, 6, 0x00},
    {collector_state, 7, 0x00},
    {collector_state, 8, 0x4d},
    {collector_state, 9, 0x00},
    {collector_state, 10, 0x00},
    {collector_state, 11, 0x00},
    {collector_state, 12, 0xff},
    {collector_state, 13, 0xff},
    {collector_state, 14, 0xff},
    {collector_state, 15, 0xff},
    {collector_state, 16, 0xff},
    {collector_state, 17, 0xff},
    {collector_state, 18, 0xff},
    {collector_state, 19, 0xff},
    {collector_state, 20, 0x00},
    {collector_state, 21, 0x00},
    {collector_state, 22, 0x00},
    {collector_state, 23, 0x00},
    {collector_state, 24, 0x00},
    {collector_state, 25, 0x00},
    {collector_state, 26, 0x00},
    {collector_state, 27, 0x00},
    {collector_state, 28, 0x00},
    {collector_state, 29, 0x00},
    {collector_state, 30, 0x00},
    {collector_state, 31, 0x00},
    {collector_state, 552, 0x00},
    {collector_state, 553, 0x00},
    {collector_state, 554, 0x00},
    {collector_state, 555, 0x00},
    {collector_state, 556, 0x00},
    {collector_state, 557, 0x00},
    {collector_state, 558, 0x00},
    {collector_state, 559, 0x00},
    {collector_state, 560, 0x00},
    {collector_state, 561, 0x00},
    {collector_state, 562, 0x00},
    {collector_state, 563, 0x00},
    {collector_state, 564, 0xff},
    {collector_state, 565, 0xff},
    {collector_state, 566, 0xff},
    {collector_state, 567, 0xff},
    {collector_state, 568, 0xff},
    {collector_state, 569, 0xff},
    {collector_state, 570, 0xff},
    {collector_state, 571, 0xff},
};
enum CollectorCalled : uint8_t { collector_calls_frame };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CollectorCall {
    CollectorCalled called{};
    uint8_t argument_count{};
    CollectorRef arguments[1]{};
    CollectorRef result{};
};
inline constexpr CollectorCall collector_calls[] = {
    {collector_calls_frame, 1, {{collector_state, 32}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 84}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 136}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 188}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 240}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 292}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 344}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 396}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 448}}, {-1, 0}},
    {collector_calls_frame, 1, {{collector_state, 500}}, {-1, 0}},
};
// End of reference cases pgnjkymttm.
// Reference cases, generated: set hskkxgzvyv, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CreateCase {
    /// Index into create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CreateCase create_cases[] = {
    {0, 1},
};
enum CreateCalled : uint8_t { create_calls_build };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateCall {
    CreateCalled called{};
    uint8_t argument_count{};
    CreateRef arguments[1]{};
    CreateRef result{};
};
inline constexpr CreateCall create_calls[] = {
    {create_calls_build, 1, {{-3, 0}}, {-1, 0}},
};
// End of reference cases hskkxgzvyv.
// Reference cases, generated: set gqnttgvrhm, 3 cases. Do not edit by hand.
enum DirectBuffer : int8_t { direct_state, direct_payload };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DirectCase {
    DirectRef self{};
    uint32_t sender{};
    uint32_t target{};
    DirectRef body{};
    uint32_t length{};
    uint8_t payload_data[3]{};
    uint32_t result{};
    /// Index into direct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DirectCase direct_cases[] = {
    {{direct_state, 0}, 123u, 91u, {direct_payload, 0}, 3u, {21u, 22u, 23u}, 0u, 0, 1},
    {{direct_state, 0}, 123u, 91u, {direct_payload, 0}, 3u, {21u, 22u, 23u}, 1u, 1, 2},
    {{direct_state, 0}, 123u, 91u, {direct_payload, 0}, 2u, {21u, 22u, 23u}, 0u, 3, 2},
};
enum DirectCalled : uint8_t { direct_calls_find, direct_calls_enqueue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DirectCall {
    DirectCalled called{};
    uint8_t argument_count{};
    DirectRef arguments[4]{};
    DirectRef result{};
};
inline constexpr DirectCall direct_calls[] = {
    {direct_calls_find, 3, {{direct_state, 0}, {-1, 91}, {-1, 1}}, {-1, 0}},
    {direct_calls_find, 3, {{direct_state, 0}, {-1, 91}, {-1, 1}}, {direct_state, 8}},
    {direct_calls_enqueue, 4, {{direct_state, 8}, {-1, 123}, {direct_payload, 0}, {-1, 3}}, {-1, 1}},
    {direct_calls_find, 3, {{direct_state, 0}, {-1, 91}, {-1, 1}}, {direct_state, 41648}},
    {direct_calls_enqueue, 4, {{direct_state, 41648}, {-1, 123}, {direct_payload, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases gqnttgvrhm.
// Reference cases, generated: set qzqrhxhwsz, 1 case. Do not edit by hand.
enum DisposeBuffer : int8_t { dispose_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisposeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DisposeCase {
    DisposeRef self{};
    uint32_t state_decoded{};
    uint32_t state_stage{};
    uint32_t state_frame{};
    uint32_t state_work{};
    /// Index into dispose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DisposeCase dispose_cases[] = {
    {{dispose_state, 0}, 1u, 2u, 3u, 4u, 0, 4},
};
enum DisposeCalled : uint8_t { dispose_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DisposeCall {
    DisposeCalled called{};
    uint8_t argument_count{};
    DisposeRef arguments[1]{};
    DisposeRef result{};
};
inline constexpr DisposeCall dispose_calls[] = {
    {dispose_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {dispose_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {dispose_calls_release, 1, {{-1, 3}}, {-1, 0}},
    {dispose_calls_release, 1, {{-1, 4}}, {-1, 0}},
};
// End of reference cases qzqrhxhwsz.
// Reference cases, generated: set vwnnwvxgxg, 2 cases. Do not edit by hand.
enum EnqueueBuffer : int8_t { enqueue_channel, enqueue_payload };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnqueueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EnqueueCase {
    uint32_t sender{};
    EnqueueRef source{};
    EnqueueRef body{};
    uint32_t length{};
    uint8_t payload_data[3]{};
    uint32_t result{};
    /// Index into enqueue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EnqueueCase enqueue_cases[] = {
    {123u, {enqueue_channel, 0}, {enqueue_payload, 0}, 3u, {29u, 30u, 31u}, 1u, 0, 1},
    {123u, {enqueue_channel, 0}, {enqueue_payload, 0}, 2u, {29u, 30u, 31u}, 0u, 1, 1},
};
enum EnqueueCalled : uint8_t { enqueue_calls_enqueue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnqueueCall {
    EnqueueCalled called{};
    uint8_t argument_count{};
    EnqueueRef arguments[4]{};
    EnqueueRef result{};
};
inline constexpr EnqueueCall enqueue_calls[] = {
    {enqueue_calls_enqueue, 4, {{enqueue_channel, 0}, {-1, 123}, {enqueue_payload, 0}, {-1, 3}}, {-1, 1}},
    {enqueue_calls_enqueue, 4, {{enqueue_channel, 0}, {-1, 123}, {enqueue_payload, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases vwnnwvxgxg.
// Reference cases, generated: set ykxmnnqprs, 1 case. Do not edit by hand.
enum FinishBuffer : int8_t { finish_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FinishRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FinishCase {
    FinishRef self{};
    /// Index into finish_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into finish_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FinishCase finish_cases[] = {
    {{finish_state, 0}, 0, 4, 0, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FinishChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FinishChange finish_changes[] = {
    {finish_state, 0, 0x10},
    {finish_state, 1, 0xea},
    {finish_state, 2, 0xe8},
    {finish_state, 3, 0x00},
};
enum FinishCalled : uint8_t { finish_calls_receiver, finish_calls_channel };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FinishCall {
    FinishCalled called{};
    uint8_t argument_count{};
    FinishRef arguments[1]{};
    FinishRef result{};
};
inline constexpr FinishCall finish_calls[] = {
    {finish_calls_receiver, 1, {{finish_state, 45824}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 41648}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 37484}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 33320}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 29156}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 24992}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 20828}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 16664}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 12500}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 8336}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 4172}}, {-1, 0}},
    {finish_calls_channel, 1, {{finish_state, 8}}, {-1, 0}},
};
// End of reference cases ykxmnnqprs.
// Reference cases, generated: set mrxzqxkxts, 4 cases. Do not edit by hand.
enum FrameBuffer : int8_t { frame_state, frame_channel, frame_bytes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FrameCase {
    FrameRef self{};
    uint32_t sender{};
    FrameRef source{};
    FrameRef state_frame{};
    uint32_t state_used{};
    int32_t channel_sequence{};
    int32_t channel_player{};
    uint32_t result{};
    /// Index into frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FrameCase frame_cases[] = {
    {{frame_state, 0}, 313u, {frame_channel, 0}, {frame_bytes, 0}, 7u, -2, 0, 1u, 0, 5, 0, 2},
    {{frame_state, 0}, 313u, {frame_channel, 0}, {frame_bytes, 0}, 12u, -28, 44, 1u, 5, 5, 2, 2},
    {{frame_state, 0}, 313u, {frame_channel, 0}, {frame_bytes, 0}, 4u, (-2147483647 - 1), 0, 1u, 10, 4, 4, 2},
    {{frame_state, 0}, 313u, {frame_channel, 0}, {frame_bytes, 0}, 10u, 37, -1, 1u, 14, 5, 6, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FrameChange frame_changes[] = {
    {frame_state, 45816, 0x04},
    {frame_bytes, 0, 0xfe},
    {frame_bytes, 1, 0xff},
    {frame_bytes, 2, 0xff},
    {frame_bytes, 3, 0xff},
    {frame_state, 45816, 0x04},
    {frame_bytes, 0, 0xff},
    {frame_bytes, 1, 0xff},
    {frame_bytes, 2, 0xff},
    {frame_bytes, 3, 0xff},
    {frame_bytes, 0, 0x00},
    {frame_bytes, 1, 0x00},
    {frame_bytes, 2, 0x00},
    {frame_bytes, 3, 0x80},
    {frame_state, 45816, 0x04},
    {frame_bytes, 0, 0xff},
    {frame_bytes, 1, 0xff},
    {frame_bytes, 2, 0xff},
    {frame_bytes, 3, 0xff},
};
enum FrameCalled : uint8_t { frame_calls_send, frame_calls_reset };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameCall {
    FrameCalled called{};
    uint8_t argument_count{};
    FrameRef arguments[4]{};
    FrameRef result{};
};
inline constexpr FrameCall frame_calls[] = {
    {frame_calls_send, 4, {{-1, 313}, {-1, 0}, {frame_bytes, 0}, {-1, 7}}, {-1, 1}},
    {frame_calls_reset, 1, {{frame_state, 0}}, {-1, 0}},
    {frame_calls_send, 4, {{-1, 313}, {-1, 44}, {frame_bytes, 0}, {-1, 12}}, {-1, 0}},
    {frame_calls_reset, 1, {{frame_state, 0}}, {-1, 0}},
    {frame_calls_send, 4, {{-1, 313}, {-1, 0}, {frame_bytes, 0}, {-1, 4}}, {-1, 0}},
    {frame_calls_reset, 1, {{frame_state, 0}}, {-1, 0}},
    {frame_calls_send, 4, {{-1, 313}, {-1, 4294967295}, {frame_bytes, 0}, {-1, 10}}, {-1, 1}},
    {frame_calls_reset, 1, {{frame_state, 0}}, {-1, 0}},
};
// End of reference cases mrxzqxkxts.
// Reference cases, generated: set yxrhmyvgky, 1 case. Do not edit by hand.
enum ManagerBuffer : int8_t { manager_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ManagerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ManagerCase {
    ManagerRef self{};
    ManagerRef result{};
    /// Index into manager_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into manager_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ManagerCase manager_cases[] = {
    {{manager_state, 0}, {manager_state, 0}, 0, 20, 0, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ManagerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ManagerChange manager_changes[] = {
    {manager_state, 0, 0x10},
    {manager_state, 1, 0xea},
    {manager_state, 2, 0xe8},
    {manager_state, 3, 0x00},
    {manager_state, 4, 0xc8},
    {manager_state, 5, 0x00},
    {manager_state, 6, 0x00},
    {manager_state, 7, 0x00},
    {manager_state, 45812, 0x00},
    {manager_state, 45813, 0x00},
    {manager_state, 45814, 0x00},
    {manager_state, 45815, 0x00},
    {manager_state, 45816, 0x00},
    {manager_state, 45817, 0x00},
    {manager_state, 45818, 0x00},
    {manager_state, 45819, 0x00},
    {manager_state, 45820, 0x00},
    {manager_state, 45821, 0x00},
    {manager_state, 45822, 0x00},
    {manager_state, 45823, 0x00},
};
enum ManagerCalled : uint8_t { manager_calls_channel, manager_calls_receiver };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ManagerCall {
    ManagerCalled called{};
    uint8_t argument_count{};
    ManagerRef arguments[2]{};
    ManagerRef result{};
};
inline constexpr ManagerCall manager_calls[] = {
    {manager_calls_channel, 1, {{manager_state, 8}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 4172}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 8336}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 12500}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 16664}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 20828}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 24992}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 29156}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 33320}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 37484}}, {-1, 0}},
    {manager_calls_channel, 1, {{manager_state, 41648}}, {-1, 0}},
    {manager_calls_receiver, 2, {{manager_state, 45824}, {manager_state, 0}}, {-1, 0}},
};
// End of reference cases yxrhmyvgky.
// Reference cases, generated: set tjqvtjvpvg, 5 cases. Do not edit by hand.
enum RatesBuffer : int8_t { rates_outgoing, rates_incoming };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RatesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RatesCase {
    RatesRef send{};
    RatesRef receive{};
    uint32_t last{};
    uint32_t sent{};
    uint32_t received{};
    uint32_t prior_sent{};
    uint32_t prior_received{};
    uint32_t send_rate{};
    uint32_t receive_rate{};
    bool last_written{};
    uint32_t last_after{};
    bool sent_written{};
    uint32_t sent_after{};
    bool received_written{};
    uint32_t received_after{};
    bool prior_sent_written{};
    uint32_t prior_sent_after{};
    bool prior_received_written{};
    uint32_t prior_received_after{};
    bool send_rate_written{};
    uint32_t send_rate_after{};
    bool receive_rate_written{};
    uint32_t receive_rate_after{};
    /// Index into rates_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RatesCase rates_cases[] = {
    {{rates_outgoing, 0}, {rates_incoming, 0}, 100u, 1011u, 503u, 303u, 82u, 57u, 98u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 8, 0, 1},
    {{rates_outgoing, 0}, {rates_incoming, 0}, 100u, 1011u, 503u, 303u, 82u, 57u, 98u, true, 131u, false, 0, false, 0, true, 1011u, true, 503u, true, 685u, true, 407u, 8, 8, 1, 1},
    {{rates_outgoing, 0}, {rates_incoming, 0}, 100u, 4294967295u, 1u, 303u, 82u, 57u, 98u, true, 201u, false, 0, false, 0, true, 4294967295u, true, 1u, true, 42524338u, true, 42524404u, 16, 8, 2, 1},
    {{rates_outgoing, 0}, {rates_incoming, 0}, 4294967285u, 7u, 18u, 303u, 82u, 57u, 98u, true, 20u, false, 0, false, 0, true, 7u, true, 18u, true, 138547045u, true, 138547270u, 24, 8, 3, 1},
    {{rates_outgoing, 0}, {rates_incoming, 0}, 8u, 1011u, 503u, 303u, 82u, 57u, 98u, true, 7u, false, 0, false, 0, true, 1011u, true, 503u, true, 0u, true, 0u, 32, 8, 4, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RatesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RatesChange rates_changes[] = {
    {rates_outgoing, 0, 0x39},
    {rates_outgoing, 1, 0x00},
    {rates_outgoing, 2, 0x00},
    {rates_outgoing, 3, 0x00},
    {rates_incoming, 0, 0x62},
    {rates_incoming, 1, 0x00},
    {rates_incoming, 2, 0x00},
    {rates_incoming, 3, 0x00},
    {rates_outgoing, 0, 0xad},
    {rates_outgoing, 1, 0x02},
    {rates_outgoing, 2, 0x00},
    {rates_outgoing, 3, 0x00},
    {rates_incoming, 0, 0x97},
    {rates_incoming, 1, 0x01},
    {rates_incoming, 2, 0x00},
    {rates_incoming, 3, 0x00},
    {rates_outgoing, 0, 0xb2},
    {rates_outgoing, 1, 0xde},
    {rates_outgoing, 2, 0x88},
    {rates_outgoing, 3, 0x02},
    {rates_incoming, 0, 0xf4},
    {rates_incoming, 1, 0xde},
    {rates_incoming, 2, 0x88},
    {rates_incoming, 3, 0x02},
    {rates_outgoing, 0, 0x65},
    {rates_outgoing, 1, 0x0f},
    {rates_outgoing, 2, 0x42},
    {rates_outgoing, 3, 0x08},
    {rates_incoming, 0, 0x46},
    {rates_incoming, 1, 0x10},
    {rates_incoming, 2, 0x42},
    {rates_incoming, 3, 0x08},
    {rates_outgoing, 0, 0x00},
    {rates_outgoing, 1, 0x00},
    {rates_outgoing, 2, 0x00},
    {rates_outgoing, 3, 0x00},
    {rates_incoming, 0, 0x00},
    {rates_incoming, 1, 0x00},
    {rates_incoming, 2, 0x00},
    {rates_incoming, 3, 0x00},
};
enum RatesCalled : uint8_t { rates_calls_clock };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RatesCall {
    RatesCalled called{};
    uint8_t argument_count{};
    RatesRef arguments[1]{};
    RatesRef result{};
};
inline constexpr RatesCall rates_calls[] = {
    {rates_calls_clock, 0, {}, {-1, 130}},
    {rates_calls_clock, 0, {}, {-1, 131}},
    {rates_calls_clock, 0, {}, {-1, 201}},
    {rates_calls_clock, 0, {}, {-1, 20}},
    {rates_calls_clock, 0, {}, {-1, 7}},
};
// End of reference cases tjqvtjvpvg.
// Reference cases, generated: set tjpyzwnkgw, 3 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseCase {
    ReleaseRef self{};
    uint32_t state_held{};
    uint32_t state_active{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReleaseCase release_cases[] = {
    {{release_state, 0}, 0u, 0u, 0, 3, 0, 11},
    {{release_state, 0}, 0u, 1u, 3, 3, 11, 11},
    {{release_state, 0}, 2u, 1u, 6, 3, 22, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReleaseChange release_changes[] = {
    {release_state, 0, 0x10},
    {release_state, 1, 0x2c},
    {release_state, 2, 0xf0},
    {release_state, 0, 0x10},
    {release_state, 1, 0x2c},
    {release_state, 2, 0xf0},
    {release_state, 0, 0x10},
    {release_state, 1, 0x2c},
    {release_state, 2, 0xf0},
};
enum ReleaseCalled : uint8_t { release_calls_free, release_calls_frame };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[1]{};
    ReleaseRef result{};
};
inline constexpr ReleaseCall release_calls[] = {
    {release_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 500}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 448}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 396}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 344}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 292}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 240}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 188}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 136}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 84}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 32}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 500}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 448}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 396}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 344}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 292}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 240}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 188}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 136}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 84}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 32}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 500}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 448}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 396}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 344}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 292}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 240}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 188}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 136}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 84}}, {-1, 0}},
    {release_calls_frame, 1, {{release_state, 32}}, {-1, 0}},
};
// End of reference cases tjpyzwnkgw.
// Reference cases, generated: set psynywzjkw, 10 cases. Do not edit by hand.
enum StatusBuffer : int8_t { status_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StatusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StatusCase {
    uint32_t code{};
    StatusRef table_begin{};
    StatusRef table_end{};
    StatusRef table_key0{};
    StatusRef table_key1{};
    StatusRef table_key2{};
    StatusRef lookup{};
    uint32_t result{};
};
inline constexpr StatusCase status_cases[] = {
    {0u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 2u},
    {1u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 3u},
    {2u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 3u},
    {3u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 3u},
    {4u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 1u},
    {5u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 1u},
    {6u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 1u},
    {7u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 2u},
    {257u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 2u},
    {4294967295u, {status_table, 16}, {status_table, 40}, {status_table, 48}, {status_table, 112}, {status_table, 176}, {status_table, 0}, 2u},
};
// End of reference cases psynywzjkw.
// Reference cases, generated: set sthjyjkwzg, 7 cases. Do not edit by hand.
enum TakeBuffer : int8_t { take_state, take_slots, take_grown, take_table, take_buffer, take_larger, take_refs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TakeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TakeCase {
    TakeRef self{};
    uint32_t kind{};
    int32_t state_index{};
    uint32_t state_count{};
    TakeRef state_packets{};
    uint32_t state_reuse{};
    TakeRef state_buffers{};
    uint32_t state_total{};
    uint32_t slots_kind{};
    TakeRef slots_owner{};
    int32_t slots_sequence{};
    TakeRef slots_next{};
    int32_t grown_free_sequence{};
    TakeRef table_item{};
    TakeRef buffer_owner{};
    int32_t buffer_index{};
    uint32_t buffer_count{};
    TakeRef buffer_first{};
    uint32_t refs_state{};
    uint32_t refs_slots{};
    uint32_t refs_grown{};
    uint32_t refs_table{};
    uint32_t refs_buffer{};
    uint32_t refs_larger{};
    TakeRef result{};
    /// Index into take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into take_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TakeCase take_cases[] = {
    {{take_state, 0}, 591751049u, -1, 100u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 0u, {-1, 0}, 0, {-1, 0}, 0, {take_buffer, 0}, {take_state, 0}, -1, 0u, {-1, 0}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_slots, 0}, 0, 8, 0, 0},
    {{take_state, 0}, 591751049u, 0, 100u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 0u, {-1, 0}, 0, {-1, 0}, 0, {take_buffer, 0}, {take_state, 0}, -1, 0u, {-1, 0}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_slots, 32}, 8, 5, 0, 0},
    {{take_state, 0}, 591751049u, 99, 100u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 0u, {-1, 0}, 0, {-1, 0}, 0, {take_buffer, 0}, {take_state, 0}, -1, 0u, {-1, 0}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_slots, 0}, 13, 5, 0, 0},
    {{take_state, 0}, 591751049u, 98, 100u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 0u, {-1, 0}, 0, {-1, 0}, 0, {take_buffer, 0}, {take_state, 0}, -1, 0u, {-1, 0}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_slots, 3168}, 18, 5, 0, 0},
    {{take_state, 0}, 591751049u, 0, 100u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 0u, {take_buffer, 0}, 0, {-1, 0}, 0, {take_buffer, 0}, {take_state, 0}, 1, 1u, {take_slots, 32}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_slots, 32}, 23, 8, 0, 2},
    {{take_state, 0}, 591751049u, 0, 1699u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 73u, {take_buffer, 0}, -2, {-1, 0}, -1, {take_buffer, 0}, {take_state, 0}, 1, 1u, {take_slots, 32}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_grown, 32}, 31, 31, 2, 2},
    {{take_state, 0}, 591751049u, 0, 1700u, {take_slots, 0}, 123u, {take_table, 0}, 1u, 0u, {take_buffer, 0}, 0, {-1, 0}, 0, {take_buffer, 0}, {take_state, 0}, 1, 1u, {take_slots, 32}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {take_slots, 32}, 62, 8, 4, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TakeChange take_changes[] = {
    {take_state, 28, 0x00},
    {take_state, 29, 0x00},
    {take_state, 30, 0x00},
    {take_state, 31, 0x00},
    {take_slots, 0, 0x89},
    {take_slots, 1, 0x67},
    {take_slots, 2, 0x45},
    {take_slots, 3, 0x23},
    {take_state, 28, 0x01},
    {take_slots, 32, 0x89},
    {take_slots, 33, 0x67},
    {take_slots, 34, 0x45},
    {take_slots, 35, 0x23},
    {take_state, 28, 0x00},
    {take_slots, 0, 0x89},
    {take_slots, 1, 0x67},
    {take_slots, 2, 0x45},
    {take_slots, 3, 0x23},
    {take_state, 28, 0x63},
    {take_slots, 3168, 0x89},
    {take_slots, 3169, 0x67},
    {take_slots, 3170, 0x45},
    {take_slots, 3171, 0x23},
    {take_state, 28, 0x01},
    {take_slots, 32, 0x89},
    {take_slots, 33, 0x67},
    {take_slots, 34, 0x45},
    {take_slots, 35, 0x23},
    {take_slots, 45, 0x00},
    {take_slots, 46, 0x00},
    {take_slots, 47, 0x00},
    {take_state, 9, 0x35},
    {take_state, 28, 0x01},
    {take_state, 41, 0xf6},
    {take_state, 44, 0xc3},
    {take_state, 45, 0x09},
    {take_state, 49, 0xf6},
    {take_state, 51, 0x38},
    {take_state, 53, 0xf6},
    {take_state, 55, 0x38},
    {take_grown, 0, 0x49},
    {take_grown, 13, 0x30},
    {take_grown, 14, 0x02},
    {take_grown, 15, 0x38},
    {take_grown, 16, 0xfe},
    {take_grown, 17, 0xff},
    {take_grown, 18, 0xff},
    {take_grown, 19, 0xff},
    {take_grown, 32, 0x89},
    {take_grown, 33, 0x67},
    {take_grown, 34, 0x45},
    {take_grown, 35, 0x23},
    {take_grown, 48, 0xff},
    {take_grown, 49, 0xff},
    {take_grown, 50, 0xff},
    {take_grown, 51, 0xff},
    {take_buffer, 4, 0x00},
    {take_buffer, 16, 0x00},
    {take_buffer, 17, 0xf6},
    {take_larger, 1, 0x30},
    {take_larger, 2, 0x02},
    {take_larger, 3, 0x38},
    {take_state, 28, 0x01},
    {take_slots, 32, 0x89},
    {take_slots, 33, 0x67},
    {take_slots, 34, 0x45},
    {take_slots, 35, 0x23},
    {take_slots, 45, 0x00},
    {take_slots, 46, 0x00},
    {take_slots, 47, 0x00},
};
enum TakeCalled : uint8_t { take_calls_eligible, take_calls_grow, take_calls_clear };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TakeCall {
    TakeCalled called{};
    uint8_t argument_count{};
    TakeRef arguments[3]{};
    TakeRef result{};
};
inline constexpr TakeCall take_calls[] = {
    {take_calls_eligible, 2, {{take_buffer, 0}, {-1, 123}}, {-1, 1}},
    {take_calls_clear, 1, {{take_buffer, 0}}, {-1, 0}},
    {take_calls_eligible, 2, {{take_buffer, 0}, {-1, 123}}, {-1, 0}},
    {take_calls_grow, 3, {{take_state, 0}, {-1, 0}, {-1, 800}}, {-1, 1}},
    {take_calls_eligible, 2, {{take_buffer, 0}, {-1, 123}}, {-1, 0}},
    {take_calls_clear, 1, {{take_buffer, 0}}, {-1, 0}},
};
// End of reference cases sthjyjkwzg.

// Reference cases, generated: set xkkzsnnqzk, 1 case. Do not edit by hand.
enum GrowthBuffer : int8_t { growth_state, growth_slots, growth_grown, growth_table, growth_buffer, growth_larger, growth_refs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GrowthRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GrowthCase {
    GrowthRef self{};
    uint32_t kind{};
    int32_t state_index{};
    uint32_t state_count{};
    GrowthRef state_packets{};
    uint32_t state_reuse{};
    GrowthRef state_buffers{};
    uint32_t state_total{};
    uint32_t slots_kind{};
    GrowthRef slots_owner{};
    int32_t slots_sequence{};
    GrowthRef slots_next{};
    int32_t grown_free_sequence{};
    GrowthRef table_item{};
    GrowthRef buffer_owner{};
    int32_t buffer_index{};
    uint32_t buffer_count{};
    GrowthRef buffer_first{};
    uint32_t refs_state{};
    uint32_t refs_slots{};
    uint32_t refs_grown{};
    uint32_t refs_table{};
    uint32_t refs_buffer{};
    uint32_t refs_larger{};
    GrowthRef result{};
    /// Index into growth_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into growth_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GrowthCase growth_cases[] = {
    {{growth_state, 0}, 591751049u, 0, 1699u, {growth_slots, 0}, 123u, {growth_table, 0}, 1u, 73u, {growth_buffer, 0}, -2, {-1, 0}, -1, {growth_buffer, 0}, {growth_state, 0}, 1, 1u, {growth_slots, 32}, 939528192u, 939532544u, 939587072u, 939667200u, 939667456u, 939668736u, {growth_grown, 32}, 0, 31, 0, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GrowthChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GrowthChange growth_changes[] = {
    {growth_state, 9, 0x35},
    {growth_state, 28, 0x01},
    {growth_state, 41, 0xf6},
    {growth_state, 44, 0xc3},
    {growth_state, 45, 0x09},
    {growth_state, 49, 0xf6},
    {growth_state, 51, 0x38},
    {growth_state, 53, 0xf6},
    {growth_state, 55, 0x38},
    {growth_grown, 0, 0x49},
    {growth_grown, 13, 0x30},
    {growth_grown, 14, 0x02},
    {growth_grown, 15, 0x38},
    {growth_grown, 16, 0xfe},
    {growth_grown, 17, 0xff},
    {growth_grown, 18, 0xff},
    {growth_grown, 19, 0xff},
    {growth_grown, 32, 0x89},
    {growth_grown, 33, 0x67},
    {growth_grown, 34, 0x45},
    {growth_grown, 35, 0x23},
    {growth_grown, 48, 0xff},
    {growth_grown, 49, 0xff},
    {growth_grown, 50, 0xff},
    {growth_grown, 51, 0xff},
    {growth_buffer, 4, 0x00},
    {growth_buffer, 16, 0x00},
    {growth_buffer, 17, 0xf6},
    {growth_larger, 1, 0x30},
    {growth_larger, 2, 0x02},
    {growth_larger, 3, 0x38},
};
enum GrowthCalled : uint8_t { growth_calls_eligible, growth_calls_allocate, growth_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GrowthCall {
    GrowthCalled called{};
    uint8_t argument_count{};
    GrowthRef arguments[2]{};
    GrowthRef result{};
};
inline constexpr GrowthCall growth_calls[] = {
    {growth_calls_eligible, 2, {{growth_buffer, 0}, {-1, 123}}, {-1, 0}},
    {growth_calls_allocate, 1, {{-1, 4}}, {growth_larger, 0}},
    {growth_calls_release, 1, {{growth_table, 0}}, {-1, 0}},
    {growth_calls_allocate, 1, {{-1, 79968}}, {growth_grown, 0}},
    {growth_calls_release, 1, {{growth_slots, 0}}, {-1, 0}},
};
// End of reference cases xkkzsnnqzk.

// Reference cases, generated: set wsppkhhtpw, 1 case. Do not edit by hand.
enum PlayersBuffer : int8_t { players_state, players_arena };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlayersCase {
    PlayersRef self{};
    uint32_t owner{};
    PlayersRef result{};
    /// Index into players_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into players_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PlayersCase players_cases[] = {
    {{players_state, 0}, 77u, {players_state, 0}, 0, 612, 0, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlayersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlayersChange players_changes[] = {
    {players_state, 0, 0x10},
    {players_state, 1, 0x2c},
    {players_state, 2, 0xf0},
    {players_state, 3, 0x00},
    {players_state, 4, 0x00},
    {players_state, 5, 0x00},
    {players_state, 6, 0x00},
    {players_state, 7, 0x00},
    {players_state, 8, 0x4d},
    {players_state, 9, 0x00},
    {players_state, 10, 0x00},
    {players_state, 11, 0x00},
    {players_state, 12, 0xff},
    {players_state, 13, 0xff},
    {players_state, 14, 0xff},
    {players_state, 15, 0xff},
    {players_state, 16, 0xff},
    {players_state, 17, 0xff},
    {players_state, 18, 0xff},
    {players_state, 19, 0xff},
    {players_state, 20, 0x00},
    {players_state, 21, 0x00},
    {players_state, 22, 0x00},
    {players_state, 23, 0x00},
    {players_state, 24, 0x00},
    {players_state, 25, 0x00},
    {players_state, 26, 0x00},
    {players_state, 27, 0x00},
    {players_state, 28, 0x00},
    {players_state, 29, 0x00},
    {players_state, 30, 0x00},
    {players_state, 31, 0x00},
    {players_state, 32, 0xff},
    {players_state, 33, 0xff},
    {players_state, 34, 0xff},
    {players_state, 35, 0xff},
    {players_state, 36, 0xff},
    {players_state, 37, 0xff},
    {players_state, 38, 0xff},
    {players_state, 39, 0xff},
    {players_state, 40, 0xff},
    {players_state, 41, 0xff},
    {players_state, 42, 0xff},
    {players_state, 43, 0xff},
    {players_state, 44, 0x00},
    {players_state, 45, 0x00},
    {players_state, 46, 0x00},
    {players_state, 47, 0x00},
    {players_state, 48, 0xff},
    {players_state, 49, 0xff},
    {players_state, 50, 0xff},
    {players_state, 51, 0xff},
    {players_state, 52, 0x00},
    {players_state, 53, 0x00},
    {players_state, 54, 0x00},
    {players_state, 55, 0x00},
    {players_state, 56, 0x00},
    {players_state, 57, 0x00},
    {players_state, 58, 0x00},
    {players_state, 59, 0x00},
    {players_state, 60, 0x00},
    {players_state, 61, 0x00},
    {players_state, 62, 0x00},
    {players_state, 63, 0x00},
    {players_state, 64, 0x00},
    {players_state, 65, 0x00},
    {players_state, 66, 0x00},
    {players_state, 67, 0x00},
    {players_state, 68, 0x00},
    {players_state, 69, 0x00},
    {players_state, 70, 0x00},
    {players_state, 71, 0x00},
    {players_state, 72, 0x00},
    {players_state, 73, 0x13},
    {players_state, 74, 0x00},
    {players_state, 75, 0x38},
    {players_state, 76, 0xff},
    {players_state, 77, 0xff},
    {players_state, 78, 0xff},
    {players_state, 79, 0xff},
    {players_state, 80, 0xff},
    {players_state, 81, 0xff},
    {players_state, 82, 0xff},
    {players_state, 83, 0xff},
    {players_state, 84, 0xff},
    {players_state, 85, 0xff},
    {players_state, 86, 0xff},
    {players_state, 87, 0xff},
    {players_state, 88, 0xff},
    {players_state, 89, 0xff},
    {players_state, 90, 0xff},
    {players_state, 91, 0xff},
    {players_state, 92, 0xff},
    {players_state, 93, 0xff},
    {players_state, 94, 0xff},
    {players_state, 95, 0xff},
    {players_state, 96, 0x00},
    {players_state, 97, 0x00},
    {players_state, 98, 0x00},
    {players_state, 99, 0x00},
    {players_state, 100, 0xff},
    {players_state, 101, 0xff},
    {players_state, 102, 0xff},
    {players_state, 103, 0xff},
    {players_state, 104, 0x00},
    {players_state, 105, 0x00},
    {players_state, 106, 0x00},
    {players_state, 107, 0x00},
    {players_state, 108, 0x00},
    {players_state, 109, 0x00},
    {players_state, 110, 0x00},
    {players_state, 111, 0x00},
    {players_state, 112, 0x00},
    {players_state, 113, 0x00},
    {players_state, 114, 0x00},
    {players_state, 115, 0x00},
    {players_state, 116, 0x00},
    {players_state, 117, 0x00},
    {players_state, 118, 0x00},
    {players_state, 119, 0x00},
    {players_state, 120, 0x00},
    {players_state, 121, 0x00},
    {players_state, 122, 0x00},
    {players_state, 123, 0x00},
    {players_state, 124, 0x0c},
    {players_state, 125, 0x2b},
    {players_state, 126, 0x00},
    {players_state, 127, 0x38},
    {players_state, 128, 0xff},
    {players_state, 129, 0xff},
    {players_state, 130, 0xff},
    {players_state, 131, 0xff},
    {players_state, 132, 0xff},
    {players_state, 133, 0xff},
    {players_state, 134, 0xff},
    {players_state, 135, 0xff},
    {players_state, 136, 0xff},
    {players_state, 137, 0xff},
    {players_state, 138, 0xff},
    {players_state, 139, 0xff},
    {players_state, 140, 0xff},
    {players_state, 141, 0xff},
    {players_state, 142, 0xff},
    {players_state, 143, 0xff},
    {players_state, 144, 0xff},
    {players_state, 145, 0xff},
    {players_state, 146, 0xff},
    {players_state, 147, 0xff},
    {players_state, 148, 0x00},
    {players_state, 149, 0x00},
    {players_state, 150, 0x00},
    {players_state, 151, 0x00},
    {players_state, 152, 0xff},
    {players_state, 153, 0xff},
    {players_state, 154, 0xff},
    {players_state, 155, 0xff},
    {players_state, 156, 0x00},
    {players_state, 157, 0x00},
    {players_state, 158, 0x00},
    {players_state, 159, 0x00},
    {players_state, 160, 0x00},
    {players_state, 161, 0x00},
    {players_state, 162, 0x00},
    {players_state, 163, 0x00},
    {players_state, 164, 0x00},
    {players_state, 165, 0x00},
    {players_state, 166, 0x00},
    {players_state, 167, 0x00},
    {players_state, 168, 0x00},
    {players_state, 169, 0x00},
    {players_state, 170, 0x00},
    {players_state, 171, 0x00},
    {players_state, 172, 0x00},
    {players_state, 173, 0x00},
    {players_state, 174, 0x00},
    {players_state, 175, 0x00},
    {players_state, 176, 0x18},
    {players_state, 177, 0x43},
    {players_state, 178, 0x00},
    {players_state, 179, 0x38},
    {players_state, 180, 0xff},
    {players_state, 181, 0xff},
    {players_state, 182, 0xff},
    {players_state, 183, 0xff},
    {players_state, 184, 0xff},
    {players_state, 185, 0xff},
    {players_state, 186, 0xff},
    {players_state, 187, 0xff},
    {players_state, 188, 0xff},
    {players_state, 189, 0xff},
    {players_state, 190, 0xff},
    {players_state, 191, 0xff},
    {players_state, 192, 0xff},
    {players_state, 193, 0xff},
    {players_state, 194, 0xff},
    {players_state, 195, 0xff},
    {players_state, 196, 0xff},
    {players_state, 197, 0xff},
    {players_state, 198, 0xff},
    {players_state, 199, 0xff},
    {players_state, 200, 0x00},
    {players_state, 201, 0x00},
    {players_state, 202, 0x00},
    {players_state, 203, 0x00},
    {players_state, 204, 0xff},
    {players_state, 205, 0xff},
    {players_state, 206, 0xff},
    {players_state, 207, 0xff},
    {players_state, 208, 0x00},
    {players_state, 209, 0x00},
    {players_state, 210, 0x00},
    {players_state, 211, 0x00},
    {players_state, 212, 0x00},
    {players_state, 213, 0x00},
    {players_state, 214, 0x00},
    {players_state, 215, 0x00},
    {players_state, 216, 0x00},
    {players_state, 217, 0x00},
    {players_state, 218, 0x00},
    {players_state, 219, 0x00},
    {players_state, 220, 0x00},
    {players_state, 221, 0x00},
    {players_state, 222, 0x00},
    {players_state, 223, 0x00},
    {players_state, 224, 0x00},
    {players_state, 225, 0x00},
    {players_state, 226, 0x00},
    {players_state, 227, 0x00},
    {players_state, 228, 0x24},
    {players_state, 229, 0x5b},
    {players_state, 230, 0x00},
    {players_state, 231, 0x38},
    {players_state, 232, 0xff},
    {players_state, 233, 0xff},
    {players_state, 234, 0xff},
    {players_state, 235, 0xff},
    {players_state, 236, 0xff},
    {players_state, 237, 0xff},
    {players_state, 238, 0xff},
    {players_state, 239, 0xff},
    {players_state, 240, 0xff},
    {players_state, 241, 0xff},
    {players_state, 242, 0xff},
    {players_state, 243, 0xff},
    {players_state, 244, 0xff},
    {players_state, 245, 0xff},
    {players_state, 246, 0xff},
    {players_state, 247, 0xff},
    {players_state, 248, 0xff},
    {players_state, 249, 0xff},
    {players_state, 250, 0xff},
    {players_state, 251, 0xff},
    {players_state, 252, 0x00},
    {players_state, 253, 0x00},
    {players_state, 254, 0x00},
    {players_state, 255, 0x00},
    {players_state, 256, 0xff},
    {players_state, 257, 0xff},
    {players_state, 258, 0xff},
    {players_state, 259, 0xff},
    {players_state, 260, 0x00},
    {players_state, 261, 0x00},
    {players_state, 262, 0x00},
    {players_state, 263, 0x00},
    {players_state, 264, 0x00},
    {players_state, 265, 0x00},
    {players_state, 266, 0x00},
    {players_state, 267, 0x00},
    {players_state, 268, 0x00},
    {players_state, 269, 0x00},
    {players_state, 270, 0x00},
    {players_state, 271, 0x00},
    {players_state, 272, 0x00},
    {players_state, 273, 0x00},
    {players_state, 274, 0x00},
    {players_state, 275, 0x00},
    {players_state, 276, 0x00},
    {players_state, 277, 0x00},
    {players_state, 278, 0x00},
    {players_state, 279, 0x00},
    {players_state, 280, 0x30},
    {players_state, 281, 0x73},
    {players_state, 282, 0x00},
    {players_state, 283, 0x38},
    {players_state, 284, 0xff},
    {players_state, 285, 0xff},
    {players_state, 286, 0xff},
    {players_state, 287, 0xff},
    {players_state, 288, 0xff},
    {players_state, 289, 0xff},
    {players_state, 290, 0xff},
    {players_state, 291, 0xff},
    {players_state, 292, 0xff},
    {players_state, 293, 0xff},
    {players_state, 294, 0xff},
    {players_state, 295, 0xff},
    {players_state, 296, 0xff},
    {players_state, 297, 0xff},
    {players_state, 298, 0xff},
    {players_state, 299, 0xff},
    {players_state, 300, 0xff},
    {players_state, 301, 0xff},
    {players_state, 302, 0xff},
    {players_state, 303, 0xff},
    {players_state, 304, 0x00},
    {players_state, 305, 0x00},
    {players_state, 306, 0x00},
    {players_state, 307, 0x00},
    {players_state, 308, 0xff},
    {players_state, 309, 0xff},
    {players_state, 310, 0xff},
    {players_state, 311, 0xff},
    {players_state, 312, 0x00},
    {players_state, 313, 0x00},
    {players_state, 314, 0x00},
    {players_state, 315, 0x00},
    {players_state, 316, 0x00},
    {players_state, 317, 0x00},
    {players_state, 318, 0x00},
    {players_state, 319, 0x00},
    {players_state, 320, 0x00},
    {players_state, 321, 0x00},
    {players_state, 322, 0x00},
    {players_state, 323, 0x00},
    {players_state, 324, 0x00},
    {players_state, 325, 0x00},
    {players_state, 326, 0x00},
    {players_state, 327, 0x00},
    {players_state, 328, 0x00},
    {players_state, 329, 0x00},
    {players_state, 330, 0x00},
    {players_state, 331, 0x00},
    {players_state, 332, 0x3c},
    {players_state, 333, 0x8b},
    {players_state, 334, 0x00},
    {players_state, 335, 0x38},
    {players_state, 336, 0xff},
    {players_state, 337, 0xff},
    {players_state, 338, 0xff},
    {players_state, 339, 0xff},
    {players_state, 340, 0xff},
    {players_state, 341, 0xff},
    {players_state, 342, 0xff},
    {players_state, 343, 0xff},
    {players_state, 344, 0xff},
    {players_state, 345, 0xff},
    {players_state, 346, 0xff},
    {players_state, 347, 0xff},
    {players_state, 348, 0xff},
    {players_state, 349, 0xff},
    {players_state, 350, 0xff},
    {players_state, 351, 0xff},
    {players_state, 352, 0xff},
    {players_state, 353, 0xff},
    {players_state, 354, 0xff},
    {players_state, 355, 0xff},
    {players_state, 356, 0x00},
    {players_state, 357, 0x00},
    {players_state, 358, 0x00},
    {players_state, 359, 0x00},
    {players_state, 360, 0xff},
    {players_state, 361, 0xff},
    {players_state, 362, 0xff},
    {players_state, 363, 0xff},
    {players_state, 364, 0x00},
    {players_state, 365, 0x00},
    {players_state, 366, 0x00},
    {players_state, 367, 0x00},
    {players_state, 368, 0x00},
    {players_state, 369, 0x00},
    {players_state, 370, 0x00},
    {players_state, 371, 0x00},
    {players_state, 372, 0x00},
    {players_state, 373, 0x00},
    {players_state, 374, 0x00},
    {players_state, 375, 0x00},
    {players_state, 376, 0x00},
    {players_state, 377, 0x00},
    {players_state, 378, 0x00},
    {players_state, 379, 0x00},
    {players_state, 380, 0x00},
    {players_state, 381, 0x00},
    {players_state, 382, 0x00},
    {players_state, 383, 0x00},
    {players_state, 384, 0x48},
    {players_state, 385, 0xa3},
    {players_state, 386, 0x00},
    {players_state, 387, 0x38},
    {players_state, 388, 0xff},
    {players_state, 389, 0xff},
    {players_state, 390, 0xff},
    {players_state, 391, 0xff},
    {players_state, 392, 0xff},
    {players_state, 393, 0xff},
    {players_state, 394, 0xff},
    {players_state, 395, 0xff},
    {players_state, 396, 0xff},
    {players_state, 397, 0xff},
    {players_state, 398, 0xff},
    {players_state, 399, 0xff},
    {players_state, 400, 0xff},
    {players_state, 401, 0xff},
    {players_state, 402, 0xff},
    {players_state, 403, 0xff},
    {players_state, 404, 0xff},
    {players_state, 405, 0xff},
    {players_state, 406, 0xff},
    {players_state, 407, 0xff},
    {players_state, 408, 0x00},
    {players_state, 409, 0x00},
    {players_state, 410, 0x00},
    {players_state, 411, 0x00},
    {players_state, 412, 0xff},
    {players_state, 413, 0xff},
    {players_state, 414, 0xff},
    {players_state, 415, 0xff},
    {players_state, 416, 0x00},
    {players_state, 417, 0x00},
    {players_state, 418, 0x00},
    {players_state, 419, 0x00},
    {players_state, 420, 0x00},
    {players_state, 421, 0x00},
    {players_state, 422, 0x00},
    {players_state, 423, 0x00},
    {players_state, 424, 0x00},
    {players_state, 425, 0x00},
    {players_state, 426, 0x00},
    {players_state, 427, 0x00},
    {players_state, 428, 0x00},
    {players_state, 429, 0x00},
    {players_state, 430, 0x00},
    {players_state, 431, 0x00},
    {players_state, 432, 0x00},
    {players_state, 433, 0x00},
    {players_state, 434, 0x00},
    {players_state, 435, 0x00},
    {players_state, 436, 0x54},
    {players_state, 437, 0xbb},
    {players_state, 438, 0x00},
    {players_state, 439, 0x38},
    {players_state, 440, 0xff},
    {players_state, 441, 0xff},
    {players_state, 442, 0xff},
    {players_state, 443, 0xff},
    {players_state, 444, 0xff},
    {players_state, 445, 0xff},
    {players_state, 446, 0xff},
    {players_state, 447, 0xff},
    {players_state, 448, 0xff},
    {players_state, 449, 0xff},
    {players_state, 450, 0xff},
    {players_state, 451, 0xff},
    {players_state, 452, 0xff},
    {players_state, 453, 0xff},
    {players_state, 454, 0xff},
    {players_state, 455, 0xff},
    {players_state, 456, 0xff},
    {players_state, 457, 0xff},
    {players_state, 458, 0xff},
    {players_state, 459, 0xff},
    {players_state, 460, 0x00},
    {players_state, 461, 0x00},
    {players_state, 462, 0x00},
    {players_state, 463, 0x00},
    {players_state, 464, 0xff},
    {players_state, 465, 0xff},
    {players_state, 466, 0xff},
    {players_state, 467, 0xff},
    {players_state, 468, 0x00},
    {players_state, 469, 0x00},
    {players_state, 470, 0x00},
    {players_state, 471, 0x00},
    {players_state, 472, 0x00},
    {players_state, 473, 0x00},
    {players_state, 474, 0x00},
    {players_state, 475, 0x00},
    {players_state, 476, 0x00},
    {players_state, 477, 0x00},
    {players_state, 478, 0x00},
    {players_state, 479, 0x00},
    {players_state, 480, 0x00},
    {players_state, 481, 0x00},
    {players_state, 482, 0x00},
    {players_state, 483, 0x00},
    {players_state, 484, 0x00},
    {players_state, 485, 0x00},
    {players_state, 486, 0x00},
    {players_state, 487, 0x00},
    {players_state, 488, 0x60},
    {players_state, 489, 0xd3},
    {players_state, 490, 0x00},
    {players_state, 491, 0x38},
    {players_state, 492, 0xff},
    {players_state, 493, 0xff},
    {players_state, 494, 0xff},
    {players_state, 495, 0xff},
    {players_state, 496, 0xff},
    {players_state, 497, 0xff},
    {players_state, 498, 0xff},
    {players_state, 499, 0xff},
    {players_state, 500, 0xff},
    {players_state, 501, 0xff},
    {players_state, 502, 0xff},
    {players_state, 503, 0xff},
    {players_state, 504, 0xff},
    {players_state, 505, 0xff},
    {players_state, 506, 0xff},
    {players_state, 507, 0xff},
    {players_state, 508, 0xff},
    {players_state, 509, 0xff},
    {players_state, 510, 0xff},
    {players_state, 511, 0xff},
    {players_state, 512, 0x00},
    {players_state, 513, 0x00},
    {players_state, 514, 0x00},
    {players_state, 515, 0x00},
    {players_state, 516, 0xff},
    {players_state, 517, 0xff},
    {players_state, 518, 0xff},
    {players_state, 519, 0xff},
    {players_state, 520, 0x00},
    {players_state, 521, 0x00},
    {players_state, 522, 0x00},
    {players_state, 523, 0x00},
    {players_state, 524, 0x00},
    {players_state, 525, 0x00},
    {players_state, 526, 0x00},
    {players_state, 527, 0x00},
    {players_state, 528, 0x00},
    {players_state, 529, 0x00},
    {players_state, 530, 0x00},
    {players_state, 531, 0x00},
    {players_state, 532, 0x00},
    {players_state, 533, 0x00},
    {players_state, 534, 0x00},
    {players_state, 535, 0x00},
    {players_state, 536, 0x00},
    {players_state, 537, 0x00},
    {players_state, 538, 0x00},
    {players_state, 539, 0x00},
    {players_state, 540, 0x6c},
    {players_state, 541, 0xeb},
    {players_state, 542, 0x00},
    {players_state, 543, 0x38},
    {players_state, 544, 0xff},
    {players_state, 545, 0xff},
    {players_state, 546, 0xff},
    {players_state, 547, 0xff},
    {players_state, 548, 0xff},
    {players_state, 549, 0xff},
    {players_state, 550, 0xff},
    {players_state, 551, 0xff},
    {players_state, 552, 0x00},
    {players_state, 553, 0x00},
    {players_state, 554, 0x00},
    {players_state, 555, 0x00},
    {players_state, 556, 0x00},
    {players_state, 557, 0x00},
    {players_state, 558, 0x00},
    {players_state, 559, 0x00},
    {players_state, 560, 0x00},
    {players_state, 561, 0x00},
    {players_state, 562, 0x00},
    {players_state, 563, 0x00},
    {players_state, 564, 0xff},
    {players_state, 565, 0xff},
    {players_state, 566, 0xff},
    {players_state, 567, 0xff},
    {players_state, 568, 0xff},
    {players_state, 569, 0xff},
    {players_state, 570, 0xff},
    {players_state, 571, 0xff},
    {players_arena, 8, 0xff},
    {players_arena, 9, 0xff},
    {players_arena, 10, 0xff},
    {players_arena, 11, 0xff},
    {players_arena, 6164, 0xff},
    {players_arena, 6165, 0xff},
    {players_arena, 6166, 0xff},
    {players_arena, 6167, 0xff},
    {players_arena, 12320, 0xff},
    {players_arena, 12321, 0xff},
    {players_arena, 12322, 0xff},
    {players_arena, 12323, 0xff},
    {players_arena, 18476, 0xff},
    {players_arena, 18477, 0xff},
    {players_arena, 18478, 0xff},
    {players_arena, 18479, 0xff},
    {players_arena, 24632, 0xff},
    {players_arena, 24633, 0xff},
    {players_arena, 24634, 0xff},
    {players_arena, 24635, 0xff},
    {players_arena, 30788, 0xff},
    {players_arena, 30789, 0xff},
    {players_arena, 30790, 0xff},
    {players_arena, 30791, 0xff},
    {players_arena, 36944, 0xff},
    {players_arena, 36945, 0xff},
    {players_arena, 36946, 0xff},
    {players_arena, 36947, 0xff},
    {players_arena, 43100, 0xff},
    {players_arena, 43101, 0xff},
    {players_arena, 43102, 0xff},
    {players_arena, 43103, 0xff},
    {players_arena, 49256, 0xff},
    {players_arena, 49257, 0xff},
    {players_arena, 49258, 0xff},
    {players_arena, 49259, 0xff},
    {players_arena, 55412, 0xff},
    {players_arena, 55413, 0xff},
    {players_arena, 55414, 0xff},
    {players_arena, 55415, 0xff},
};
enum PlayersCalled : uint8_t { players_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayersCall {
    PlayersCalled called{};
    uint8_t argument_count{};
    PlayersRef arguments[1]{};
    PlayersRef result{};
};
inline constexpr PlayersCall players_calls[] = {
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 0}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 6156}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 12312}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 18468}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 24624}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 30780}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 36936}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 43092}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 49248}},
    {players_calls_allocate, 1, {{-1, 6156}}, {players_arena, 55404}},
};
// End of reference cases wsppkhhtpw.

// Reference cases, generated: set hrxrgzrnyj, 4 cases. Do not edit by hand.
enum DeliveryBuffer : int8_t { delivery_state, delivery_channel, delivery_bytes, delivery_game, delivery_body, delivery_frame, delivery_options, delivery_loss, delivery_link, delivery_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeliveryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DeliveryCase {
    DeliveryRef self{};
    uint32_t sender{};
    DeliveryRef source{};
    DeliveryRef state_frame{};
    uint32_t state_used{};
    int32_t channel_sequence{};
    int32_t channel_player{};
    uint32_t game_stored{};
    DeliveryRef game_link{};
    DeliveryRef options_loss{};
    uint8_t loss_enabled{};
    uint32_t loss_percent{};
    DeliveryRef link_methods{};
    DeliveryRef match{};
    DeliveryRef settings{};
    uint32_t guaranteed{};
    uint32_t remembered{};
    DeliveryRef staged{};
    DeliveryRef wire{};
    uint8_t pending{};
    uint32_t size{};
    uint32_t result{};
    bool remembered_written{};
    uint32_t remembered_after{};
    bool pending_written{};
    uint8_t pending_after{};
    bool size_written{};
    uint32_t size_after{};
    /// Index into delivery_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into delivery_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DeliveryCase delivery_cases[] = {
    {{delivery_state, 0}, 313u, {delivery_channel, 0}, {delivery_bytes, 0}, 7u, -2, 0, 1u, {delivery_link, 0}, {delivery_loss, 0}, 0u, 0u, {delivery_methods, 0}, {delivery_game, 0}, {delivery_options, 0}, 1u, 123u, {delivery_body, 0}, {delivery_frame, 0}, 0u, 0u, 1u, true, 0u, false, 0, false, 0, 0, 22, 0, 2},
    {{delivery_state, 0}, 313u, {delivery_channel, 0}, {delivery_bytes, 0}, 12u, -28, 44, 1u, {delivery_link, 0}, {delivery_loss, 0}, 0u, 0u, {delivery_methods, 0}, {delivery_game, 0}, {delivery_options, 0}, 1u, 123u, {delivery_body, 0}, {delivery_frame, 0}, 0u, 0u, 1u, true, 44u, false, 0, false, 0, 22, 32, 2, 1},
    {{delivery_state, 0}, 313u, {delivery_channel, 0}, {delivery_bytes, 0}, 4u, (-2147483647 - 1), 0, 1u, {delivery_link, 0}, {delivery_loss, 0}, 0u, 0u, {delivery_methods, 0}, {delivery_game, 0}, {delivery_options, 0}, 1u, 123u, {delivery_body, 0}, {delivery_frame, 0}, 0u, 0u, 1u, true, 0u, false, 0, false, 0, 54, 9, 3, 1},
    {{delivery_state, 0}, 313u, {delivery_channel, 0}, {delivery_bytes, 0}, 10u, 37, -1, 1u, {delivery_link, 0}, {delivery_loss, 0}, 0u, 0u, {delivery_methods, 0}, {delivery_game, 0}, {delivery_options, 0}, 1u, 123u, {delivery_body, 0}, {delivery_frame, 0}, 0u, 0u, 1u, true, 4294967295u, false, 0, false, 0, 63, 28, 4, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DeliveryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DeliveryChange delivery_changes[] = {
    {delivery_state, 45816, 0x04},
    {delivery_bytes, 0, 0xfe},
    {delivery_bytes, 1, 0xff},
    {delivery_bytes, 2, 0xff},
    {delivery_bytes, 3, 0xff},
    {delivery_body, 0, 0xfe},
    {delivery_body, 1, 0xff},
    {delivery_body, 2, 0xff},
    {delivery_body, 3, 0xff},
    {delivery_body, 4, 0xa5},
    {delivery_body, 5, 0xa5},
    {delivery_body, 6, 0xa5},
    {delivery_frame, 0, 0x03},
    {delivery_frame, 1, 0xeb},
    {delivery_frame, 2, 0x03},
    {delivery_frame, 3, 0xfd},
    {delivery_frame, 4, 0xfb},
    {delivery_frame, 5, 0xfa},
    {delivery_frame, 6, 0xf9},
    {delivery_frame, 7, 0xa5},
    {delivery_frame, 8, 0xa5},
    {delivery_frame, 9, 0xa5},
    {delivery_state, 45816, 0x04},
    {delivery_bytes, 0, 0xff},
    {delivery_bytes, 1, 0xff},
    {delivery_bytes, 2, 0xff},
    {delivery_bytes, 3, 0xff},
    {delivery_body, 0, 0xff},
    {delivery_body, 1, 0xff},
    {delivery_body, 2, 0xff},
    {delivery_body, 3, 0xff},
    {delivery_body, 4, 0xa5},
    {delivery_body, 5, 0xa5},
    {delivery_body, 6, 0xa5},
    {delivery_body, 7, 0xa5},
    {delivery_body, 8, 0xa5},
    {delivery_body, 9, 0xa5},
    {delivery_body, 10, 0xa5},
    {delivery_body, 11, 0xa5},
    {delivery_frame, 0, 0x03},
    {delivery_frame, 1, 0x42},
    {delivery_frame, 2, 0x07},
    {delivery_frame, 3, 0xfc},
    {delivery_frame, 4, 0xfb},
    {delivery_frame, 5, 0xfa},
    {delivery_frame, 6, 0xf9},
    {delivery_frame, 7, 0xa2},
    {delivery_frame, 8, 0xad},
    {delivery_frame, 9, 0xac},
    {delivery_frame, 10, 0xaf},
    {delivery_frame, 11, 0xae},
    {delivery_frame, 12, 0xa5},
    {delivery_frame, 13, 0xa5},
    {delivery_frame, 14, 0xa5},
    {delivery_bytes, 0, 0x00},
    {delivery_bytes, 1, 0x00},
    {delivery_bytes, 2, 0x00},
    {delivery_bytes, 3, 0x80},
    {delivery_body, 3, 0x80},
    {delivery_frame, 0, 0x03},
    {delivery_frame, 1, 0x03},
    {delivery_frame, 3, 0x03},
    {delivery_frame, 6, 0x80},
    {delivery_state, 45816, 0x04},
    {delivery_bytes, 0, 0xff},
    {delivery_bytes, 1, 0xff},
    {delivery_bytes, 2, 0xff},
    {delivery_bytes, 3, 0xff},
    {delivery_body, 0, 0xff},
    {delivery_body, 1, 0xff},
    {delivery_body, 2, 0xff},
    {delivery_body, 3, 0xff},
    {delivery_body, 4, 0xa5},
    {delivery_body, 5, 0xa5},
    {delivery_body, 6, 0xa5},
    {delivery_body, 7, 0xa5},
    {delivery_body, 8, 0xa5},
    {delivery_body, 9, 0xa5},
    {delivery_frame, 0, 0x03},
    {delivery_frame, 1, 0xe5},
    {delivery_frame, 2, 0x05},
    {delivery_frame, 3, 0xfc},
    {delivery_frame, 4, 0xfb},
    {delivery_frame, 5, 0xfa},
    {delivery_frame, 6, 0xf9},
    {delivery_frame, 7, 0xa2},
    {delivery_frame, 8, 0xad},
    {delivery_frame, 9, 0xac},
    {delivery_frame, 10, 0xa5},
    {delivery_frame, 11, 0xa5},
    {delivery_frame, 12, 0xa5},
};
enum DeliveryCalled : uint8_t { delivery_calls_send, delivery_calls_count };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DeliveryCall {
    DeliveryCalled called{};
    uint8_t argument_count{};
    DeliveryRef arguments[6]{};
    DeliveryRef result{};
};
inline constexpr DeliveryCall delivery_calls[] = {
    {delivery_calls_send, 6, {{delivery_link, 0}, {-1, 313}, {-1, 0}, {-1, 1}, {delivery_frame, 0}, {-1, 10}}, {-1, 0}},
    {delivery_calls_count, 3, {{-1, 10}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {delivery_calls_send, 6, {{delivery_link, 0}, {-1, 313}, {-1, 44}, {-1, 1}, {delivery_frame, 0}, {-1, 15}}, {-1, 2289500350}},
    {delivery_calls_send, 6, {{delivery_link, 0}, {-1, 313}, {-1, 0}, {-1, 1}, {delivery_frame, 0}, {-1, 7}}, {-1, 2289500350}},
    {delivery_calls_send, 6, {{delivery_link, 0}, {-1, 313}, {-1, 4294967295}, {-1, 1}, {delivery_frame, 0}, {-1, 13}}, {-1, 0}},
    {delivery_calls_count, 3, {{-1, 13}, {-1, 13}, {-1, 1}}, {-1, 0}},
};
// End of reference cases hrxrgzrnyj.
// Reference cases, generated: set zrgmxkptgt, 1 case. Do not edit by hand.
enum TimingBuffer : int8_t { timing_state };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TimingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TimingCase {
    TimingRef self{};
    TimingRef result{};
    /// Index into timing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into timing_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TimingCase timing_cases[] = {
    {{timing_state, 0}, {timing_state, 0}, 0, 68, 0, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TimingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TimingChange timing_changes[] = {
    {timing_state, 0, 0xff},
    {timing_state, 1, 0xff},
    {timing_state, 2, 0xff},
    {timing_state, 3, 0xff},
    {timing_state, 4, 0x00},
    {timing_state, 5, 0x00},
    {timing_state, 6, 0x00},
    {timing_state, 7, 0x00},
    {timing_state, 8, 0x00},
    {timing_state, 9, 0x00},
    {timing_state, 10, 0x00},
    {timing_state, 11, 0x00},
    {timing_state, 12, 0x00},
    {timing_state, 13, 0x00},
    {timing_state, 14, 0x00},
    {timing_state, 15, 0x00},
    {timing_state, 16, 0xfe},
    {timing_state, 17, 0xff},
    {timing_state, 18, 0xff},
    {timing_state, 19, 0xff},
    {timing_state, 20, 0xff},
    {timing_state, 21, 0xff},
    {timing_state, 22, 0xff},
    {timing_state, 23, 0xff},
    {timing_state, 24, 0x00},
    {timing_state, 25, 0x00},
    {timing_state, 26, 0x00},
    {timing_state, 27, 0x00},
    {timing_state, 28, 0xff},
    {timing_state, 29, 0xff},
    {timing_state, 30, 0xff},
    {timing_state, 31, 0xff},
    {timing_state, 32, 0x00},
    {timing_state, 33, 0x00},
    {timing_state, 34, 0x00},
    {timing_state, 35, 0x00},
    {timing_state, 36, 0x00},
    {timing_state, 37, 0x00},
    {timing_state, 38, 0x00},
    {timing_state, 39, 0x00},
    {timing_state, 40, 0x00},
    {timing_state, 41, 0x00},
    {timing_state, 42, 0x00},
    {timing_state, 43, 0x00},
    {timing_state, 44, 0x00},
    {timing_state, 45, 0x00},
    {timing_state, 46, 0x00},
    {timing_state, 47, 0x00},
    {timing_state, 48, 0x00},
    {timing_state, 49, 0x00},
    {timing_state, 50, 0x00},
    {timing_state, 51, 0x00},
    {timing_state, 52, 0x00},
    {timing_state, 53, 0x00},
    {timing_state, 54, 0x00},
    {timing_state, 55, 0x00},
    {timing_state, 56, 0x00},
    {timing_state, 57, 0x00},
    {timing_state, 58, 0x00},
    {timing_state, 59, 0x00},
    {timing_state, 60, 0x00},
    {timing_state, 61, 0x00},
    {timing_state, 62, 0x00},
    {timing_state, 63, 0x00},
    {timing_state, 64, 0xff},
    {timing_state, 65, 0xff},
    {timing_state, 66, 0xff},
    {timing_state, 67, 0xff},
};
enum TimingCalled : uint8_t { timing_calls_reuse, timing_calls_interval };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TimingCall {
    TimingCalled called{};
    uint8_t argument_count{};
    TimingRef arguments[2]{};
    TimingRef result{};
};
inline constexpr TimingCall timing_calls[] = {
    {timing_calls_reuse, 2, {{timing_state, 0}, {-1, 4000}}, {-1, 0}},
    {timing_calls_interval, 2, {{timing_state, 0}, {-1, 200}}, {-1, 0}},
};
// End of reference cases zrgmxkptgt.
// clang-format on

/// Applies one case to the original contents, retaining every unchanged byte.
template <class Image, class Case, class Changes>
void apply_changes(Image& image, const Case& sample, const Changes& changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span{&image, 1});
    for (const auto& change :
         std::span{changes}.subspan(sample.first_change, sample.change_count)) {
        if (change.buffer == buffer)
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
}

template <class T>
bool same(const T& a, const T& b) {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}

template <class T>
T marked() {
    T value{};
    auto bytes = std::as_writable_bytes(std::span{&value, 1});
    std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
    return value;
}

void check_addresses() {
    for (const auto& c : address_cases) {
        const char* text = std::string_view{c.name} == "empty" ? "" : c.name;
        OA_CHECK(net_classify_dotted_address(text) == c.result);
        const char* p = text;
        for (const auto& call : std::span{address_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == address_calls_digit) {
                while (*p == '.')
                    ++p;
                OA_CHECK(*p++ == call.arguments[0].offset);
            } else if (call.called == address_calls_copy_text) {
                OA_CHECK(call.arguments[1].buffer == address_text);
                OA_CHECK(call.arguments[2].offset == 16);
            } else {
                OA_CHECK(call.called == address_calls_thread);
                OA_CHECK(call.result.buffer == address_runtime);
            }
        }
    }
    std::string last_key;
    AddressHooks hooks{&last_key, [](void* ctx, const char* key) -> const char* {
                           auto& text = *static_cast<std::string*>(ctx);
                           text = key;
                           if (text == "TCPIP_ADDRESS_APPEARS_TO_BE_RESERVED")
                               return "reserved";
                           if (text == "TCPIP_ADDRESS_IS_VALID")
                               return "valid";
                           if (text == "TCPIP_ADDRESS_MALFORMED")
                               return "malformed";
                           return text.c_str();
                       }};
    constexpr std::string_view labels[] = {"", "reserved", "valid", "malformed"};
    for (const auto& c : status_cases) {
        last_key.clear();
        const auto* result = net_report_tcpip_address_status(c.code, hooks);
        OA_CHECK(!last_key.empty());
        OA_CHECK(result == labels[c.result]);
    }
}

void check_rates() {
    using net::TrafficStats;
    constexpr oa::ui::traffic_readout::Counters counters{
        {offsetof(TrafficStats, sent_bytes)},
        {offsetof(TrafficStats, received_bytes)},
        {offsetof(TrafficStats, rates.sampled_sent_bytes)},
        {offsetof(TrafficStats, rates.sampled_received_bytes)},
        {offsetof(TrafficStats, rates.send_rate)},
        {offsetof(TrafficStats, rates.receive_rate)},
        {offsetof(TrafficStats, rates.sample_time)}
    };
    for (const auto& c : rates_cases) {
        TrafficStats stats{};
        stats.sent_bytes = c.sent;
        stats.received_bytes = c.received;
        stats.rates = {c.last, c.prior_sent, c.prior_received, c.send_rate, c.receive_rate};
        auto expected = stats;
        if (c.last_written)
            expected.rates.sample_time = c.last_after;
        if (c.prior_sent_written)
            expected.rates.sampled_sent_bytes = c.prior_sent_after;
        if (c.prior_received_written)
            expected.rates.sampled_received_bytes = c.prior_received_after;
        if (c.send_rate_written)
            expected.rates.send_rate = c.send_rate_after;
        if (c.receive_rate_written)
            expected.rates.receive_rate = c.receive_rate_after;
        auto outgoing = marked<uint32_t>();
        auto incoming = marked<uint32_t>();
        apply_changes(outgoing, c, rates_changes, rates_outgoing);
        apply_changes(incoming, c, rates_changes, rates_incoming);
        uint32_t sent{}, received{};
        OA_CHECK(c.call_count == 1);
        const auto now = static_cast<uint32_t>(rates_calls[c.first_call].result.offset);
        oa::ui::traffic_readout::sample_rates(
            reinterpret_cast<uint8_t*>(&stats), sizeof(stats), counters, now, &sent, &received
        );
        OA_CHECK(sent == outgoing);
        OA_CHECK(received == incoming);
        OA_CHECK(same(stats, expected));
    }
}

#pragma pack(push, 1)

struct CondenserState {
    oa_ref32 decoded{};
    uint32_t reserved{};
    uint32_t retry{};
    uint32_t length{};
    oa_ref32 stage{};
    oa_ref32 work{};
    oa_ref32 frame{};
    uint8_t pending{};
    uint32_t staged{};
    uint32_t target{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(CondenserState, 37);
OA_ASSERT_OFFSET(CondenserState, decoded, 0);
OA_ASSERT_OFFSET(CondenserState, reserved, 4);
OA_ASSERT_OFFSET(CondenserState, retry, 8);
OA_ASSERT_OFFSET(CondenserState, length, 12);
OA_ASSERT_OFFSET(CondenserState, stage, 16);
OA_ASSERT_OFFSET(CondenserState, work, 20);
OA_ASSERT_OFFSET(CondenserState, frame, 24);
OA_ASSERT_OFFSET(CondenserState, pending, 28);
OA_ASSERT_OFFSET(CondenserState, staged, 29);
OA_ASSERT_OFFSET(CondenserState, target, 33);

void check_buffers() {
    for (const auto& c : buffers_cases) {
        auto state = marked<CondenserState>();
        apply_changes(state, c, buffers_changes, buffers_state);
        net::Condenser condenser{};
        condenser.retry_pending = true;
        condenser.decoded_length = 19;
        condenser.staged_length = 31;
        condenser.target_id = 43;
        net::condenser_init(&condenser);
        OA_CHECK(condenser.retry_pending == (state.retry != 0));
        OA_CHECK(condenser.decoded_length == state.length);
        OA_CHECK(condenser.staged_length == state.staged);
        OA_CHECK(condenser.target_id == state.target);
        const oa_ref32 ids[] = {state.decoded, state.stage, state.frame, state.work};
        const size_t sizes[] = {
            sizeof condenser.decoded, sizeof condenser.staged, sizeof condenser.frame, 2800
        };
        OA_CHECK(c.call_count == 4);
        for (size_t i = 0; i < c.call_count; ++i) {
            const auto& call = buffers_calls[c.first_call + i];
            OA_CHECK(call.result.offset == ids[i]);
            OA_CHECK(call.arguments[0].offset == static_cast<int64_t>(sizes[i]));
        }
    }
    // The shared condenser owns its arrays inline. No external allocation survives its scope.
    static_assert(std::is_trivially_destructible_v<net::Condenser>);
    for (const auto& c : dispose_cases) {
        const oa_ref32 ids[] = {c.state_decoded, c.state_stage, c.state_frame, c.state_work};
        OA_CHECK(c.call_count == 4);
        for (size_t i = 0; i < c.call_count; ++i)
            OA_CHECK(dispose_calls[c.first_call + i].arguments[0].offset == ids[i]);
    }
}

/// Player slots begin unused, with one owned record ring each.
KingdomsPlayerFrame open_slot(size_t index) {
    KingdomsPlayerFrame player{};
    player.peer_id = player.saved_to = player.last_sequence = player.saved_capacity = -1;
    player.queue.from_id = player.queue.to_id = -1;
    player.queue.ring = static_cast<oa_ref32>(index + 1);
    return player;
}

struct Lifetime {
    KingdomsSendQueue queue{};
    KingdomsNetChannel before_timing{};
    std::vector<KingdomsNetChannel*> started{};
    std::vector<KingdomsNetChannel*> stopped{};
    std::vector<KingdomsPlayerFrame*> opened{};
    std::vector<KingdomsPlayerFrame*> closed{};
    std::array<std::unique_ptr<uint8_t[]>, 2> blocks{};
    std::array<KingdomsRecordRing, 10> rings{};
    PacketStorage storage{77, 11, 13, blocks};

    PacketHooks services() {
        PacketHooks hooks{};
        hooks.context = this;
        hooks.set_reuse = [](void* ctx, KingdomsNetChannel& ch, uint32_t ms) {
            auto& s = *static_cast<Lifetime*>(ctx);
            OA_CHECK(s.opened.empty());
            s.started.push_back(&ch);
            s.before_timing = ch;
            OA_CHECK(ms == timing_calls[0].arguments[1].offset);
            ch.reuse_ticks = 120;
        };
        hooks.set_interval = [](void* ctx, KingdomsNetChannel& ch, uint32_t ms) {
            auto& s = *static_cast<Lifetime*>(ctx);
            OA_CHECK(!s.started.empty() && s.started.back() == &ch);
            OA_CHECK(ch.reuse_ticks == 120);
            OA_CHECK(ms == timing_calls[1].arguments[1].offset);
            ch.interval_ticks = 6;
        };
        hooks.open_player = [](void* ctx, KingdomsPlayerFrame& player) {
            auto& s = *static_cast<Lifetime*>(ctx);
            player = open_slot(s.opened.size());
            s.rings[s.opened.size()].write_index = -1;
            s.opened.push_back(&player);
        };
        hooks.close_player = [](void* ctx, KingdomsPlayerFrame& player) {
            auto& s = *static_cast<Lifetime*>(ctx);
            OA_CHECK(s.stopped.empty());
            s.closed.push_back(&player);
        };
        hooks.close_channel = [](void* ctx, KingdomsNetChannel& ch) {
            auto& s = *static_cast<Lifetime*>(ctx);
            OA_CHECK(s.closed.size() == 10);
            s.stopped.push_back(&ch);
        };
        return hooks;
    }
};

/// Checks the target within the owning record, including direction of iteration.
template <class Record, class Member, class Call>
void check_object(const Record& record, const Member* member, const Call& call) {
    OA_CHECK(
        reinterpret_cast<const uint8_t*>(member) ==
        reinterpret_cast<const uint8_t*>(&record) + call.arguments[0].offset
    );
}

KingdomsNetChannel expected_channel() {
    auto expected = marked<KingdomsNetChannel>();
    apply_changes(expected, channel_cases[0], channel_changes, channel_state);
    return expected;
}

void check_channels() {
    for (const auto& c : channel_cases) {
        Lifetime life{};
        auto ch = marked<KingdomsNetChannel>();
        OA_CHECK(&net_construct_packet_channel(ch, life.services()) == &ch);
        auto expected = marked<KingdomsNetChannel>();
        apply_changes(expected, c, channel_changes, channel_state);
        OA_CHECK(same(expected, ch));
        OA_CHECK(life.started.size() == 1);
        for (const auto& t : timing_cases) {
            auto before = marked<KingdomsNetChannel>();
            apply_changes(before, t, timing_changes, timing_state);
            OA_CHECK(same(life.before_timing, before));
            OA_CHECK(t.call_count == 2);
            OA_CHECK(timing_calls[t.first_call].called == timing_calls_reuse);
            OA_CHECK(timing_calls[t.first_call + 1].called == timing_calls_interval);
        }
    }
}

/// Map each allocated ring to its one-based slot in the receiver's storage.
KingdomsFrameReceiver expected_collector(const PlayersCase& c, const PacketStorage& storage) {
    auto expected = marked<KingdomsFrameReceiver>();
    apply_changes(expected, c, players_changes, players_state);
    OA_CHECK(expected.operations != 0);
    expected.operations = storage.collector_operations;
    const auto base = expected.players[0].queue.ring;
    OA_CHECK(base != 0);
    OA_CHECK(c.call_count == std::size(expected.players));
    for (size_t i = 0; i < std::size(expected.players); ++i) {
        const auto& allocation = players_calls[c.first_call + i];
        OA_CHECK(allocation.called == players_calls_allocate);
        OA_CHECK(allocation.arguments[0].offset == sizeof(KingdomsRecordRing));
        OA_CHECK(allocation.result.buffer == players_arena);
        const auto offset = expected.players[i].queue.ring - base;
        OA_CHECK(offset == allocation.result.offset);
        OA_CHECK(offset % sizeof(KingdomsRecordRing) == 0);
        expected.players[i].queue.ring =
            static_cast<oa_ref32>(offset / sizeof(KingdomsRecordRing) + 1);
    }
    return expected;
}

void check_collectors() {
    for (const auto& c : collector_cases) {
        Lifetime life{};
        life.storage.manager = c.owner;
        auto& receiver = life.queue.receiver;
        receiver = marked<KingdomsFrameReceiver>();
        OA_CHECK(
            &net_construct_packet_collector(receiver, life.storage, life.services()) == &receiver
        );
        auto expected = marked<KingdomsFrameReceiver>();
        apply_changes(expected, c, collector_changes, collector_state);
        OA_CHECK(expected.operations != 0);
        expected.operations = life.storage.collector_operations;
        OA_CHECK(life.opened.size() == c.call_count);
        for (size_t i = 0; i < life.opened.size(); ++i)
            check_object(receiver, life.opened[i], collector_calls[c.first_call + i]);
        for (const auto& p : players_cases) {
            OA_CHECK(p.owner == c.owner);
            OA_CHECK(p.result.buffer == players_state && p.result.offset == 0);
            const auto populated = expected_collector(p, life.storage);
            std::ranges::copy(populated.players, expected.players);
            OA_CHECK(same(expected, receiver));
            OA_CHECK(same(populated, receiver));
            decltype(life.rings) rings{};
            apply_changes(rings, p, players_changes, players_arena);
            OA_CHECK(same(rings, life.rings));
        }
    }
    for (const auto& c : release_cases) {
        Lifetime life{};
        auto& receiver = life.queue.receiver;
        receiver.held_buffer = c.state_held;
        receiver.receive_buffer = c.state_active;
        for (auto& block : life.blocks)
            block = std::make_unique<uint8_t[]>(8);
        auto expected = receiver;
        apply_changes(expected, c, release_changes, release_state);
        OA_CHECK(expected.operations != 0);
        expected.operations = life.storage.collector_operations;
        net_destroy_packet_collector(receiver, life.storage, life.services());
        OA_CHECK(same(expected, receiver));
        const auto& release = release_calls[c.first_call];
        OA_CHECK(release.called == release_calls_free);
        for (size_t i = 0; i < life.blocks.size(); ++i)
            OA_CHECK(
                (life.blocks[i] == nullptr) ==
                (static_cast<int64_t>(i + 1) == release.arguments[0].offset)
            );
        OA_CHECK(life.closed.size() + 1 == c.call_count);
        for (size_t i = 0; i < life.closed.size(); ++i)
            check_object(receiver, life.closed[i], release_calls[c.first_call + 1 + i]);
    }
}

void check_managers() {
    for (const auto& c : manager_cases) {
        Lifetime life{};
        auto& queue = life.queue;
        queue = marked<KingdomsSendQueue>();
        auto expected = queue;
        apply_changes(expected, c, manager_changes, manager_state);
        OA_CHECK(expected.operations != 0);
        expected.operations = life.storage.manager_operations;
        OA_CHECK(&net_construct_packet_manager(queue, life.storage, life.services()) == &queue);
        OA_CHECK(life.started.size() + 1 == c.call_count);
        for (size_t i = 0; i < life.started.size(); ++i) {
            const auto& call = manager_calls[c.first_call + i];
            OA_CHECK(call.called == manager_calls_channel);
            check_object(queue, life.started[i], call);
            expected.channels[i] = expected_channel();
        }
        const auto& last = manager_calls[c.first_call + c.call_count - 1];
        OA_CHECK(last.called == manager_calls_receiver);
        check_object(queue, &queue.receiver, last);
        OA_CHECK(last.arguments[1].buffer == manager_state);
        expected.receiver = expected_collector(players_cases[0], life.storage);
        OA_CHECK(life.opened.size() == 10);
        OA_CHECK(same(expected, queue));
        for (const auto& start : create_cases) {
            Lifetime session{};
            session.queue = marked<KingdomsSendQueue>();
            net_create_packet_manager(session.queue, session.storage, session.services());
            OA_CHECK(start.call_count == 1);
            OA_CHECK(create_calls[start.first_call].called == create_calls_build);
            OA_CHECK(same(expected, session.queue));
        }
        for (const auto& finish : finish_cases) {
            queue.operations = 0;
            queue.receiver.operations = 0;
            expected = queue;
            apply_changes(expected, finish, finish_changes, finish_state);
            OA_CHECK(expected.operations != 0);
            expected.operations = life.storage.manager_operations;
            expected.receiver.operations = life.storage.collector_operations;
            net_destroy_packet_manager(queue, life.storage, life.services());
            OA_CHECK(same(queue, expected));
            OA_CHECK(life.closed.size() == 10);
            check_object(queue, &queue.receiver, finish_calls[finish.first_call]);
            OA_CHECK(life.stopped.size() + 1 == finish.call_count);
            for (size_t i = 0; i < life.stopped.size(); ++i)
                check_object(queue, life.stopped[i], finish_calls[finish.first_call + 1 + i]);
        }
    }
}

struct Enqueues {
    KingdomsSendQueue queue{};
    KingdomsNetChannel* found{};
    KingdomsNetChannel* used{};
    uint32_t sender{};
    uint32_t target{};
    uint32_t create{};
    uint32_t result{};
    size_t calls{};
    std::span<const uint8_t> payload{};

    PacketHooks services() {
        PacketHooks hooks{};
        hooks.context = this;
        hooks.find = [](void* ctx, KingdomsSendQueue& q, uint32_t id, uint32_t open) {
            auto& s = *static_cast<Enqueues*>(ctx);
            OA_CHECK(&s.queue == &q);
            OA_CHECK(s.calls == 0);
            ++s.calls;
            s.target = id;
            s.create = open;
            return s.found;
        };
        hooks.enqueue =
            [](void* ctx, KingdomsNetChannel& ch, uint32_t sender, std::span<const uint8_t> data) {
                auto& s = *static_cast<Enqueues*>(ctx);
                ++s.calls;
                s.used = &ch;
                s.sender = sender;
                s.payload = data;
                return s.result;
            };
        return hooks;
    }

    template <class Call>
    void check(const Call& call, const uint8_t* bytes) const {
        OA_CHECK(used == found);
        OA_CHECK(sender == call.arguments[1].offset);
        OA_CHECK(payload.data() == bytes);
        OA_CHECK(static_cast<int64_t>(payload.size()) == call.arguments[3].offset);
    }
};

void check_enqueues() {
    for (const auto& c : enqueue_cases) {
        Enqueues s{};
        auto& ch = s.queue.channels[6];
        s.found = &ch;
        const auto& call = enqueue_calls[c.first_call];
        s.result = static_cast<uint32_t>(call.result.offset);
        OA_CHECK(
            net_enqueue_packet_drop_id(c.sender, ch, {c.payload_data, c.length}, s.services()) ==
            c.result
        );
        OA_CHECK(s.calls == c.call_count);
        s.check(call, c.payload_data);
    }
    for (const auto& c : direct_cases) {
        Enqueues s{};
        const auto& find = direct_calls[c.first_call];
        OA_CHECK(find.called == direct_calls_find);
        if (find.result.buffer == direct_state) {
            for (auto& ch : s.queue.channels)
                if (reinterpret_cast<uint8_t*>(&ch) ==
                    reinterpret_cast<uint8_t*>(&s.queue) + find.result.offset)
                    s.found = &ch;
            OA_CHECK(s.found != nullptr);
            s.result = static_cast<uint32_t>(direct_calls[c.first_call + 1].result.offset);
        }
        OA_CHECK(
            net_enqueue_directed_packet(
                s.queue, c.sender, c.target, {c.payload_data, c.length}, s.services()
            ) == c.result
        );
        OA_CHECK(s.calls == c.call_count);
        OA_CHECK(s.target == find.arguments[1].offset);
        OA_CHECK(s.create == find.arguments[2].offset);
        if (c.call_count == 2) {
            const auto& append = direct_calls[c.first_call + 1];
            OA_CHECK(append.called == direct_calls_enqueue);
            s.check(append, c.payload_data);
            check_object(s.queue, s.used, append);
        }
    }
}

struct Delivery {
    const FrameCall& send;
    const DeliveryCall& datagram;
    std::array<uint8_t, 16> transmitted{};
    KingdomsSendQueue queue{};
    net::Condenser condenser{};
    net::TrafficStats stats{};
    size_t calls{};
    uint32_t used{};

    static uint32_t transmit(
        void* ctx, uint32_t from, uint32_t to, uint32_t flags, const uint8_t* data, uint32_t size
    ) {
        auto& s = *static_cast<Delivery*>(ctx);
        OA_CHECK(s.calls == 0);
        ++s.calls;
        OA_CHECK(s.queue.frame_used == s.used);
        OA_CHECK(from == s.send.arguments[0].offset);
        OA_CHECK(to == s.send.arguments[1].offset);
        OA_CHECK(s.condenser.staged_length == s.send.arguments[3].offset);
        const auto& args = s.datagram.arguments;
        OA_CHECK(args[0].buffer == delivery_link);
        OA_CHECK(from == args[1].offset);
        OA_CHECK(to == args[2].offset);
        OA_CHECK(flags == args[3].offset);
        OA_CHECK(args[4].buffer == delivery_frame && args[4].offset == 0);
        OA_CHECK(size == args[5].offset);
        OA_CHECK(
            size <= s.transmitted.size() && std::equal(data, data + size, s.transmitted.begin())
        );
        return static_cast<uint32_t>(s.datagram.result.offset);
    }

    static void reset(void* ctx, KingdomsSendQueue& q) {
        auto& s = *static_cast<Delivery*>(ctx);
        OA_CHECK(&s.queue == &q);
        OA_CHECK(s.calls == 1);
        ++s.calls;
        q.frame_used = q.frame_bytes ? 4 : 0;
    }
};

void check_frames() {
    static_assert(std::size(frame_cases) == std::size(delivery_cases));
    for (size_t i = 0; i < std::size(frame_cases); ++i) {
        const auto& c = frame_cases[i];
        const auto& live = delivery_cases[i];
        const auto& send = frame_calls[c.first_call];
        OA_CHECK(send.called == frame_calls_send);
        OA_CHECK(frame_calls[c.first_call + 1].called == frame_calls_reset);
        const auto& datagram = delivery_calls[live.first_call];
        OA_CHECK(datagram.called == delivery_calls_send);
        OA_CHECK((datagram.result.offset == 0) == (send.result.offset != 0));
        OA_CHECK(live.sender == c.sender && live.state_used == c.state_used);
        OA_CHECK(
            live.channel_player == c.channel_player && live.channel_sequence == c.channel_sequence
        );
        Delivery d{send, datagram};
        apply_changes(d.transmitted, live, delivery_changes, delivery_frame);
        d.condenser.target_id = live.remembered;
        d.queue.frame_bytes = 1;
        d.used = d.queue.frame_used = c.state_used;
        auto expected = d.queue;
        auto after_reset = d.queue;
        apply_changes(expected, c, frame_changes, frame_state);
        apply_changes(after_reset, live, delivery_changes, delivery_state);
        KingdomsNetChannel ch{};
        ch.frame_number = c.channel_sequence;
        ch.player_id = c.channel_player;
        auto frame = marked<std::array<uint8_t, 12>>();
        auto stamped = frame;
        apply_changes(stamped, c, frame_changes, frame_bytes);
        const net::NetTransport wire{&d, Delivery::transmit};
        FrameDelivery delivery{
            d.condenser,
            wire,
            d.stats,
            live.game_stored,
            live.guaranteed != 0,
            live.loss_enabled != 0,
            static_cast<int32_t>(live.loss_percent)
        };
        PacketHooks hooks{};
        hooks.context = &d;
        hooks.reset_frame = Delivery::reset;
        OA_CHECK(
            net_send_channel_frame(
                d.queue, c.sender, ch, std::span{frame}.first(c.state_used), delivery, hooks
            ) == c.result
        );
        OA_CHECK(c.result == live.result);
        OA_CHECK(d.calls == c.call_count);
        OA_CHECK(same(d.queue, expected));
        OA_CHECK(same(d.queue, after_reset));
        OA_CHECK(frame == stamped);
        auto sent = marked<std::array<uint8_t, 12>>();
        apply_changes(sent, live, delivery_changes, delivery_bytes);
        OA_CHECK(frame == sent);
        std::array<uint8_t, 13> staged{};
        apply_changes(staged, live, delivery_changes, delivery_body);
        OA_CHECK(std::ranges::equal(staged, std::span{d.condenser.staged}.first(staged.size())));
        OA_CHECK(d.condenser.target_id == live.remembered_after);
        OA_CHECK(d.condenser.staged_length == live.size_after);
        OA_CHECK(d.condenser.retry_pending == (live.pending_after != 0));
        if (live.call_count == 2) {
            const auto& count = delivery_calls[live.first_call + 1];
            OA_CHECK(count.called == delivery_calls_count);
            OA_CHECK(d.stats.sent_bytes == count.arguments[0].offset);
            OA_CHECK(d.stats.condensed_bytes == count.arguments[1].offset);
            OA_CHECK(d.stats.sent_datagrams == 1);
        } else {
            OA_CHECK(live.call_count == 1);
            OA_CHECK(
                d.stats.sent_datagrams == 0 && d.stats.sent_bytes == 0 &&
                d.stats.condensed_bytes == 0
            );
        }
    }
}

struct Pool {
    KingdomsNetChannel channel{};
    std::array<KingdomsNetPacket, 1700> slots{};
    std::array<KingdomsNetPacket, 2499> grown{};
    std::span<const TakeCall> calls{};
    KingdomsSendBuffer buffer{};
    oa_ref32 table{};
    oa_ref32 larger{};
    oa_ref32 grown_ref{};
    oa_ref32 larger_ref{};

    const TakeCall& next(TakeCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            std::abort();
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    PacketHooks services() {
        PacketHooks hooks{};
        hooks.context = this;
        hooks.eligible = [](void* ctx, oa_ref32 owner, uint32_t ticks) {
            auto& s = *static_cast<Pool*>(ctx);
            // An unexpected retry must fail the check without spinning on the busy packet.
            if (s.calls.empty()) {
                OA_CHECK(!s.calls.empty());
                return 1u;
            }
            const auto& call = s.next(take_calls_eligible);
            OA_CHECK(call.arguments[0].buffer == take_buffer);
            OA_CHECK(owner == s.table);
            OA_CHECK(ticks == call.arguments[1].offset);
            return static_cast<uint32_t>(call.result.offset);
        };
        hooks.clear_buffer = [](void* ctx, oa_ref32 owner) {
            auto& s = *static_cast<Pool*>(ctx);
            if (s.calls.empty()) {
                OA_CHECK(!s.calls.empty());
                return;
            }
            const auto& call = s.next(take_calls_clear);
            OA_CHECK(call.arguments[0].buffer == take_buffer);
            OA_CHECK(owner == s.table);
            s.slots[1].buffer = 0;
        };
        hooks.grow = [](void* ctx,
                        KingdomsNetChannel& ch,
                        uint32_t buffers,
                        uint32_t packets,
                        std::span<KingdomsNetPacket>& pool) {
            auto& s = *static_cast<Pool*>(ctx);
            const auto& call = s.next(take_calls_grow);
            OA_CHECK(&ch == &s.channel);
            OA_CHECK(buffers == call.arguments[1].offset);
            OA_CHECK(packets == call.arguments[2].offset);
            OA_CHECK(ch.buffer_count == 1 && s.buffer.packet_count == 1);
            OA_CHECK(s.buffer.first_packet == 1 && pool.data() == s.slots.data());
            OA_CHECK(ch.packet_index == 0);
            s.larger = s.table;
            ch.buffers = s.larger_ref;
            s.grown[0] = pool[1];
            s.grown[1].sequence = -1;
            s.buffer.first_packet = 0;
            s.buffer.first = s.grown_ref;
            ch.queue_head = ch.queue_tail = s.grown_ref;
            ch.packet_count += packets;
            ch.packet_index = 0;
            ch.packets = s.grown_ref;
            pool = s.grown;
            return static_cast<uint32_t>(call.result.offset);
        };
        return hooks;
    }
};

/// The pool owner supplies separate references for both tables and both packet arrays.
template <class Case>
void prepare_pool(Pool& s, const Case& c) {
    s.channel.packet_count = c.state_count;
    s.channel.packet_index = c.state_index;
    s.channel.reuse_ticks = c.state_reuse;
    s.channel.packets = c.refs_slots;
    s.channel.buffers = c.refs_table;
    s.channel.buffer_count = c.state_total;
    s.table = c.refs_buffer;
    s.buffer.owner = c.refs_state;
    s.buffer.first_packet = c.buffer_index;
    s.buffer.packet_count = c.buffer_count;
    if (c.buffer_first.buffer >= 0)
        s.buffer.first = c.refs_slots + static_cast<uint32_t>(c.buffer_first.offset);
    s.slots[1].kind = c.slots_kind;
    s.slots[1].sequence = c.slots_sequence;
    s.slots[1].buffer = c.slots_owner.buffer < 0 ? 0 : c.refs_buffer;
    s.grown_ref = c.refs_grown;
    s.larger_ref = c.refs_larger;
    for (auto& slot : std::span{s.grown}.subspan(2))
        slot.sequence = c.grown_free_sequence;
}

/// Check the retained packet, both allocations and the caller's retry against the finished pool.
void check_growth(
    const Pool& s,
    const TakeCase& c,
    std::span<KingdomsNetPacket> pool,
    const KingdomsNetPacket& packet
) {
    for (const auto& live : growth_cases) {
        Pool retained{};
        prepare_pool(retained, live);
        OA_CHECK(live.kind == c.kind);
        OA_CHECK(live.call_count == 5);
        const auto calls = std::span{growth_calls}.subspan(live.first_call, live.call_count);
        OA_CHECK(calls[0].called == growth_calls_eligible);
        OA_CHECK(calls[0].arguments[0].buffer == growth_buffer);
        OA_CHECK(calls[0].arguments[1].offset == s.channel.reuse_ticks);
        OA_CHECK(calls[0].result.offset == take_calls[c.first_call].result.offset);
        OA_CHECK(calls[1].called == growth_calls_allocate);
        OA_CHECK(calls[1].arguments[0].offset == sizeof(s.larger));
        OA_CHECK(calls[1].result.buffer == growth_larger);
        OA_CHECK(calls[2].called == growth_calls_release);
        OA_CHECK(calls[2].arguments[0].buffer == growth_table);
        OA_CHECK(calls[3].called == growth_calls_allocate);
        OA_CHECK(calls[3].arguments[0].offset == sizeof(s.grown));
        OA_CHECK(calls[3].result.buffer == growth_grown);
        OA_CHECK(calls[4].called == growth_calls_release);
        OA_CHECK(calls[4].arguments[0].buffer == growth_slots);
        apply_changes(retained.channel, live, growth_changes, growth_state);
        apply_changes(retained.slots, live, growth_changes, growth_slots);
        apply_changes(retained.grown, live, growth_changes, growth_grown);
        apply_changes(retained.buffer, live, growth_changes, growth_buffer);
        apply_changes(retained.larger, live, growth_changes, growth_larger);
        OA_CHECK(same(s.channel, retained.channel));
        OA_CHECK(same(s.slots, retained.slots));
        OA_CHECK(same(s.grown, retained.grown));
        OA_CHECK(same(s.buffer, retained.buffer));
        OA_CHECK(s.larger == retained.larger && s.table == retained.table);
        OA_CHECK(live.result.buffer == growth_grown);
        OA_CHECK(pool.data() == s.grown.data() && pool.size() == retained.channel.packet_count);
        OA_CHECK(
            reinterpret_cast<const uint8_t*>(&packet) ==
            reinterpret_cast<const uint8_t*>(s.grown.data()) + live.result.offset
        );
    }
}

void check_pool() {
    for (const auto& c : take_cases) {
        Pool s{};
        prepare_pool(s, c);
        auto expected = s;
        apply_changes(expected.channel, c, take_changes, take_state);
        apply_changes(expected.slots, c, take_changes, take_slots);
        apply_changes(expected.grown, c, take_changes, take_grown);
        apply_changes(expected.buffer, c, take_changes, take_buffer);
        apply_changes(expected.larger, c, take_changes, take_larger);
        s.calls = std::span{take_calls}.subspan(c.first_call, c.call_count);
        auto pool = std::span{s.slots}.first(c.state_count);
        auto& packet = net_take_packet_from_pool(s.channel, pool, c.kind, s.services());
        OA_CHECK(s.calls.empty());
        OA_CHECK(same(s.channel, expected.channel));
        OA_CHECK(same(s.slots, expected.slots));
        OA_CHECK(same(s.grown, expected.grown));
        OA_CHECK(same(s.buffer, expected.buffer));
        OA_CHECK(s.larger == expected.larger && s.table == expected.table);
        auto* start = c.result.buffer == take_slots ? s.slots.data() : s.grown.data();
        OA_CHECK(pool.data() == start && pool.size() == expected.channel.packet_count);
        OA_CHECK(
            reinterpret_cast<uint8_t*>(&packet) ==
            reinterpret_cast<uint8_t*>(start) + c.result.offset
        );
        if (c.result.buffer == take_grown)
            check_growth(s, c, pool, packet);
    }
}
#ifndef _WIN32
/// A missing service or storage block must stop the session before it can write outside the block.
template <class Operation>
void expect_abort(Operation operation) {
    const auto child = fork();
    if (child == 0) {
        operation();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}

void check_session_errors() {
    expect_abort([] {
        KingdomsNetChannel channel{};
        channel.packet_count = 2;
        std::array<KingdomsNetPacket, 2> slots{};
        auto pool = std::span<KingdomsNetPacket>{slots}.first(1);
        net_take_packet_from_pool(channel, pool, 1, {});
    });
    expect_abort([] {
        Lifetime life{};
        life.queue.receiver.receive_buffer = 3;
        net_destroy_packet_collector(life.queue.receiver, life.storage, life.services());
    });
    const auto send = [](size_t capacity, bool connected) {
        Delivery d{frame_calls[0], delivery_calls[0]};
        d.queue.frame_bytes = 1;
        d.queue.frame_used = 7;
        KingdomsNetChannel channel{};
        std::array<uint8_t, 7> frame{};
        const net::NetTransport wire{&d, connected ? Delivery::transmit : nullptr};
        FrameDelivery delivery{d.condenser, wire, d.stats, 1, true, false, 0};
        PacketHooks hooks{};
        hooks.context = &d;
        hooks.reset_frame = Delivery::reset;
        (void)net_send_channel_frame(
            d.queue, 313, channel, std::span{frame}.first(capacity), delivery, hooks
        );
    };
    expect_abort([&] { send(6, true); });
    expect_abort([&] { send(7, false); });
}
#endif
} // namespace

int main() {
    check_addresses();
    check_rates();
    check_buffers();
    check_channels();
    check_collectors();
    check_managers();
    check_enqueues();
    check_frames();
    check_pool();
#ifndef _WIN32
    check_session_errors();
#endif
    return oa::test::check_exit_status();
}
