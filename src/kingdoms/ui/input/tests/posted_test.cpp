// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Posted interface events.

#include "oa/kingdoms/ui/input.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>

namespace input = oa::kingdoms::ui::input;

// clang-format off
// Reference cases, generated: set ksqzqttzgq, 6 cases. Do not edit by hand.
enum PeekPostedBuffer : int8_t { peek_posted_service };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PeekPostedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PeekPostedCase {
    const char* name{};
    int32_t service_capacity{};
    int32_t service_write{};
    int32_t service_read{};
    int32_t service_slot0{};
    int32_t service_slot1{};
    int32_t service_slot29{};
    uint32_t filter{};
    int32_t result{};
    bool filter_written{};
    uint32_t filter_after{};
    /// Index into peek_posted_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into peek_posted_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PeekPostedCase peek_posted_cases[] = {
    {"empty", 30, 0, 0, 65, 0, 0, 0u, 0, false, 0, 0, 0, 0, 1},
    {"first event", 30, 1, 0, 65, 66, 0, 0u, 65, false, 0, 0, 0, 1, 1},
    {"second slot", 30, 2, 1, 65, 66, 0, 0u, 66, false, 0, 0, 0, 2, 1},
    {"wrapped slot", 30, 0, 29, 0, 0, 90, 0u, 90, false, 0, 0, 0, 3, 1},
    {"filter rejects", 30, 1, 0, 65, 0, 0, 11514128u, 0, true, 65u, 0, 1, 4, 1},
    {"filter keeps", 30, 1, 0, 256, 0, 0, 11514128u, 256, true, 256u, 1, 0, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PeekPostedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PeekPostedChange peek_posted_changes[] = {
    {peek_posted_service, 212, 0x01},
};
enum PeekPostedCalled : uint8_t { peek_posted_calls_service_object };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PeekPostedCall {
    PeekPostedCalled called{};
    uint8_t argument_count{};
    PeekPostedRef arguments[1]{};
    PeekPostedRef result{};
};
inline constexpr PeekPostedCall peek_posted_calls[] = {
    {peek_posted_calls_service_object, 0, {}, {peek_posted_service, 0}},
    {peek_posted_calls_service_object, 0, {}, {peek_posted_service, 0}},
    {peek_posted_calls_service_object, 0, {}, {peek_posted_service, 0}},
    {peek_posted_calls_service_object, 0, {}, {peek_posted_service, 0}},
    {peek_posted_calls_service_object, 0, {}, {peek_posted_service, 0}},
    {peek_posted_calls_service_object, 0, {}, {peek_posted_service, 0}},
};
// End of reference cases ksqzqttzgq.

// Reference cases, generated: set yztrwppszw, 6 cases. Do not edit by hand.
enum ReadPostedBuffer : int8_t { read_posted_service };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadPostedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReadPostedCase {
    const char* name{};
    int32_t service_capacity{};
    int32_t service_write{};
    int32_t service_read{};
    int32_t service_slot0{};
    int32_t service_slot1{};
    int32_t service_slot29{};
    uint32_t filter{};
    int32_t result{};
    bool filter_written{};
    uint32_t filter_after{};
    /// Index into read_posted_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_posted_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReadPostedCase read_posted_cases[] = {
    {"empty", 30, 0, 0, 65, 0, 0, 0u, 0, false, 0, 0, 0, 0, 1},
    {"takes first", 30, 2, 0, 65, 66, 0, 0u, 65, false, 0, 0, 1, 1, 1},
    {"takes second", 30, 2, 1, 65, 66, 0, 0u, 66, false, 0, 1, 1, 2, 1},
    {"wraps", 30, 0, 29, 0, 0, 90, 0u, 90, false, 0, 2, 1, 3, 1},
    {"filter rejects", 30, 1, 0, 65, 0, 0, 11514128u, 0, true, 65u, 3, 1, 4, 1},
    {"filter keeps", 30, 1, 0, 256, 0, 0, 11514128u, 256, true, 256u, 4, 1, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadPostedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReadPostedChange read_posted_changes[] = {
    {read_posted_service, 212, 0x01},
    {read_posted_service, 212, 0x02},
    {read_posted_service, 212, 0x00},
    {read_posted_service, 212, 0x01},
    {read_posted_service, 212, 0x01},
};
enum ReadPostedCalled : uint8_t { read_posted_calls_service_object };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadPostedCall {
    ReadPostedCalled called{};
    uint8_t argument_count{};
    ReadPostedRef arguments[1]{};
    ReadPostedRef result{};
};
inline constexpr ReadPostedCall read_posted_calls[] = {
    {read_posted_calls_service_object, 0, {}, {read_posted_service, 0}},
    {read_posted_calls_service_object, 0, {}, {read_posted_service, 0}},
    {read_posted_calls_service_object, 0, {}, {read_posted_service, 0}},
    {read_posted_calls_service_object, 0, {}, {read_posted_service, 0}},
    {read_posted_calls_service_object, 0, {}, {read_posted_service, 0}},
    {read_posted_calls_service_object, 0, {}, {read_posted_service, 0}},
};
// End of reference cases yztrwppszw.

// Reference cases, generated: set hsjtywvtmr, 5 cases. Do not edit by hand.
enum PostedLimitBuffer : int8_t { posted_limit_service };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PostedLimitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PostedLimitCase {
    const char* name{};
    int32_t limit{};
    int32_t service_capacity{};
    int32_t service_write{};
    int32_t service_read{};
    /// Index into posted_limit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into posted_limit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PostedLimitCase posted_limit_cases[] = {
    {"eight", 8, 1, 4, 3, 0, 3, 0, 2},
    {"zero", 0, 4, 1, 1, 3, 3, 2, 2},
    {"thirty", 30, 1, 2, 2, 6, 3, 4, 2},
    {"thirty one caps", 31, 1, 2, 2, 9, 3, 6, 2},
    {"negative stays", -1, 9, 3, 3, 12, 6, 8, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PostedLimitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PostedLimitChange posted_limit_changes[] = {
    {posted_limit_service, 84, 0x08},
    {posted_limit_service, 208, 0x00},
    {posted_limit_service, 212, 0x00},
    {posted_limit_service, 84, 0x00},
    {posted_limit_service, 208, 0x00},
    {posted_limit_service, 212, 0x00},
    {posted_limit_service, 84, 0x1e},
    {posted_limit_service, 208, 0x00},
    {posted_limit_service, 212, 0x00},
    {posted_limit_service, 84, 0x1e},
    {posted_limit_service, 208, 0x00},
    {posted_limit_service, 212, 0x00},
    {posted_limit_service, 84, 0xff},
    {posted_limit_service, 85, 0xff},
    {posted_limit_service, 86, 0xff},
    {posted_limit_service, 87, 0xff},
    {posted_limit_service, 208, 0x00},
    {posted_limit_service, 212, 0x00},
};
enum PostedLimitCalled : uint8_t { posted_limit_calls_service_object };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PostedLimitCall {
    PostedLimitCalled called{};
    uint8_t argument_count{};
    PostedLimitRef arguments[1]{};
    PostedLimitRef result{};
};
inline constexpr PostedLimitCall posted_limit_calls[] = {
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
    {posted_limit_calls_service_object, 0, {}, {posted_limit_service, 0}},
};
// End of reference cases hsjtywvtmr.
// clang-format on

int32_t echo_event(int32_t event, void* context) {
    auto* seen = static_cast<int32_t*>(context);
    *seen = event;
    return event;
}

void fill_ring(
    std::array<uint8_t, 256>& bytes,
    uint8_t fill,
    int32_t capacity,
    int32_t write,
    int32_t read,
    int32_t slot0,
    int32_t slot1,
    int32_t slot29
) {
    bytes.fill(fill);
    auto store = [&](uint32_t offset, int32_t value) {
        std::memcpy(bytes.data() + offset, &value, sizeof value);
    };
    store(input::posted_capacity_at, capacity);
    store(input::posted_write_at, write);
    store(input::posted_read_at, read);
    store(input::posted_slots_at, slot0);
    store(input::posted_slots_at + 4, slot1);
    store(input::posted_slots_at + 29 * 4, slot29);
}

void expect_bytes(
    const std::array<uint8_t, 256>& bytes,
    std::array<uint8_t, 256> expected,
    int8_t buffer,
    const auto& changes,
    uint32_t first,
    uint32_t count
) {
    for (uint32_t i = 0; i < count; ++i) {
        const auto& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        expected[change.offset] = change.value;
    }
    OA_CHECK(bytes == expected);
}

void run_peek(const PeekPostedCase& item) {
    std::array<uint8_t, 256> bytes{};
    fill_ring(
        bytes,
        0,
        item.service_capacity,
        item.service_write,
        item.service_read,
        item.service_slot0,
        item.service_slot1,
        item.service_slot29
    );
    auto expected = bytes;
    int32_t seen = -1;
    input::PostedFilter filter = item.filter == 0 ? nullptr : echo_event;
    const int32_t result = input::peek_posted(bytes.data(), filter, &seen);
    OA_CHECK(result == item.result);
    if (item.filter != 0) {
        OA_CHECK(item.filter_written);
        OA_CHECK(seen == static_cast<int32_t>(item.filter_after));
    } else {
        OA_CHECK(!item.filter_written);
        OA_CHECK(seen == -1);
    }
    expect_bytes(
        bytes,
        expected,
        peek_posted_service,
        peek_posted_changes,
        item.first_change,
        item.change_count
    );
    OA_CHECK(item.call_count == 1);
    OA_CHECK(peek_posted_calls[item.first_call].called == peek_posted_calls_service_object);
    OA_CHECK(peek_posted_calls[item.first_call].argument_count == 0);
}

void run_read(const ReadPostedCase& item) {
    std::array<uint8_t, 256> bytes{};
    fill_ring(
        bytes,
        0,
        item.service_capacity,
        item.service_write,
        item.service_read,
        item.service_slot0,
        item.service_slot1,
        item.service_slot29
    );
    auto expected = bytes;
    int32_t seen = -1;
    input::PostedFilter filter = item.filter == 0 ? nullptr : echo_event;
    const int32_t result = input::read_posted(bytes.data(), filter, &seen);
    OA_CHECK(result == item.result);
    if (item.filter != 0) {
        OA_CHECK(item.filter_written);
        OA_CHECK(seen == static_cast<int32_t>(item.filter_after));
    } else {
        OA_CHECK(!item.filter_written);
        OA_CHECK(seen == -1);
    }
    expect_bytes(
        bytes,
        expected,
        read_posted_service,
        read_posted_changes,
        item.first_change,
        item.change_count
    );
    OA_CHECK(item.call_count == 1);
    OA_CHECK(read_posted_calls[item.first_call].called == read_posted_calls_service_object);
}

void run_limit(const PostedLimitCase& item) {
    std::array<uint8_t, 256> bytes{};
    fill_ring(bytes, 0x5a, item.service_capacity, item.service_write, item.service_read, 0, 0, 0);
    auto expected = bytes;
    input::set_posted_limit(bytes.data(), item.limit);
    expect_bytes(
        bytes,
        expected,
        posted_limit_service,
        posted_limit_changes,
        item.first_change,
        item.change_count
    );
    OA_CHECK(item.call_count == 2);
    OA_CHECK(posted_limit_calls[item.first_call].called == posted_limit_calls_service_object);
    OA_CHECK(posted_limit_calls[item.first_call + 1].argument_count == 0);
}

int32_t reject_and_extend(int32_t event, void* context) {
    auto* service = static_cast<uint8_t*>(context);
    if (event == 65) {
        const int32_t posted = 7;
        const int32_t write = 2;
        std::memcpy(service + input::posted_slots_at + sizeof(int32_t), &posted, sizeof posted);
        std::memcpy(service + input::posted_write_at, &write, sizeof write);
        return 1;
    }
    return 0;
}

int main() {
    std::array<uint8_t, 256> one{};
    fill_ring(one, 0, 30, 1, 0, 1, 0, 0);
    OA_CHECK(input::peek_posted(one.data(), nullptr, nullptr) == 1);
    OA_CHECK(input::read_posted(one.data(), nullptr, nullptr) == 1);
    std::array<uint8_t, 256> extended{};
    fill_ring(extended, 0, 30, 1, 0, 65, 0, 0);
    OA_CHECK(input::peek_posted(extended.data(), reject_and_extend, extended.data()) == 7);
    for (const PeekPostedCase& item : peek_posted_cases)
        run_peek(item);
    for (const ReadPostedCase& item : read_posted_cases)
        run_read(item);
    for (const PostedLimitCase& item : posted_limit_cases)
        run_limit(item);
    return oa::test::check_exit_status();
}
