// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Empty-seat defaults, retained player fields and the edition's join data.
#include "prepare_seat.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;

// Reference cases, generated: set tgnzzjhvzr, 1 case. Do not edit by hand.
enum PrepareSeatBuffer : int8_t { prepare_seat_seat, prepare_seat_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PrepareSeatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PrepareSeatCase {
    const char* name{};
    PrepareSeatRef player{};
    uint8_t info_colour{};
    uint16_t info_version{};
    uint8_t info_flags_hi{};
    PrepareSeatRef string_copy{};
    PrepareSeatRef result{};
    /// Index into prepare_seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into prepare_seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PrepareSeatCase prepare_seat_cases[] = {
    {"occupied seat and used player info",
     {prepare_seat_seat, 0},
     7u,
     65535u,
     255u,
     {-1, 196864},
     {prepare_seat_seat, 0},
     0,
     40,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PrepareSeatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PrepareSeatChange prepare_seat_changes[] = {
    {prepare_seat_seat, 0, 0x00},   {prepare_seat_seat, 1, 0x00},   {prepare_seat_seat, 2, 0x00},
    {prepare_seat_seat, 3, 0x00},   {prepare_seat_seat, 80, 0x00},  {prepare_seat_seat, 81, 0x12},
    {prepare_seat_seat, 82, 0x00},  {prepare_seat_seat, 83, 0x38},  {prepare_seat_seat, 132, 0x00},
    {prepare_seat_seat, 133, 0x00}, {prepare_seat_seat, 134, 0x00}, {prepare_seat_seat, 135, 0x00},
    {prepare_seat_seat, 136, 0x00}, {prepare_seat_seat, 137, 0x00}, {prepare_seat_seat, 138, 0x00},
    {prepare_seat_seat, 139, 0x00}, {prepare_seat_seat, 140, 0x00}, {prepare_seat_seat, 141, 0x00},
    {prepare_seat_seat, 142, 0x00}, {prepare_seat_seat, 143, 0x00}, {prepare_seat_seat, 144, 0x00},
    {prepare_seat_seat, 145, 0x00}, {prepare_seat_seat, 146, 0x00}, {prepare_seat_seat, 147, 0x00},
    {prepare_seat_seat, 148, 0x00}, {prepare_seat_seat, 149, 0x00}, {prepare_seat_seat, 150, 0x00},
    {prepare_seat_seat, 151, 0x00}, {prepare_seat_seat, 234, 0x00}, {prepare_seat_seat, 235, 0x0a},
    {prepare_seat_info, 134, 0x00}, {prepare_seat_info, 140, 0x11}, {prepare_seat_info, 141, 0x00},
    {prepare_seat_info, 142, 0x15}, {prepare_seat_info, 143, 0x34}, {prepare_seat_info, 144, 0x2e},
    {prepare_seat_info, 145, 0x30}, {prepare_seat_info, 146, 0x42}, {prepare_seat_info, 147, 0x42},
    {prepare_seat_info, 155, 0x00},
};

enum PrepareSeatCalled : uint8_t { prepare_seat_calls_allocate, prepare_seat_calls_copy_label };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PrepareSeatCall {
    PrepareSeatCalled called{};
    uint8_t argument_count{};
    PrepareSeatRef arguments[3]{};
    PrepareSeatRef result{};
};

inline constexpr PrepareSeatCall prepare_seat_calls[] = {
    {prepare_seat_calls_allocate, 1, {{-1, 156}}, {prepare_seat_info, 0}},
    {prepare_seat_calls_copy_label,
     3,
     {{prepare_seat_info, 143}, {-3, 0}, {-1, 6}},
     {prepare_seat_info, 143}},
};
// End of reference cases tgnzzjhvzr.

// clang-format off
// Reference cases, generated: set yvqqyjhnny, 6 cases. Do not edit by hand.
enum SeatStatusBuffer : int8_t { seat_status_seat, seat_status_info };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatStatusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SeatStatusCase {
    const char* name{};
    SeatStatusRef player{};
    int32_t controller{};
    SeatStatusRef seat_info{};
    uint8_t seat_status{};
    uint8_t info_role{};
    /// Index into seat_status_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SeatStatusCase seat_status_cases[] = {
    {"vacant", {seat_status_seat, 0}, 0, {seat_status_info, 0}, 1u, 7u, 0, 2},
    {"local", {seat_status_seat, 0}, 1, {seat_status_info, 0}, 1u, 7u, 2, 1},
    {"computer", {seat_status_seat, 0}, 2, {seat_status_info, 0}, 1u, 7u, 3, 2},
    {"remote", {seat_status_seat, 0}, 3, {seat_status_info, 0}, 1u, 7u, 5, 1},
    {"saved controller with low byte three", {seat_status_seat, 0}, 259, {seat_status_info, 0}, 1u, 7u, 6, 2},
    {"unchanged", {seat_status_seat, 0}, 2, {seat_status_info, 0}, 2u, 2u, 8, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatStatusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SeatStatusChange seat_status_changes[] = {
    {seat_status_seat, 234, 0x00},
    {seat_status_info, 132, 0x00},
    {seat_status_info, 132, 0x01},
    {seat_status_seat, 234, 0x02},
    {seat_status_info, 132, 0x02},
    {seat_status_seat, 234, 0x03},
    {seat_status_seat, 234, 0x03},
    {seat_status_info, 132, 0x03},
};
// End of reference cases yvqqyjhnny.
// clang-format on

KingdomsPlayerInfo* player_info(void* context, oa::kingdoms::oa_ref32 reference) {
    OA_CHECK(reference == 1);
    return static_cast<KingdomsPlayerInfo*>(context);
}

void check_status(const SeatStatusCase& sample) {
    KingdomsPlayer seat{};
    seat.status = sample.seat_status;
    seat.player_info = 1;
    oa::kingdoms::KingdomsNetPlayerSetup setup{};
    setup.role = sample.info_role;
    auto info = std::bit_cast<KingdomsPlayerInfo>(setup);
    auto expected_seat = seat;
    auto expected_info = info;
    auto seat_bytes = std::as_writable_bytes(std::span{&expected_seat, 1});
    auto info_bytes = std::as_writable_bytes(std::span{&expected_info, 1});
    for (const auto& change :
         std::span{seat_status_changes}.subspan(sample.first_change, sample.change_count)) {
        auto bytes = change.buffer == seat_status_seat ? seat_bytes : info_bytes;
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    oa::kingdoms::app::set_status<player_info>(&info, seat, sample.controller);
    OA_CHECK(std::memcmp(&seat, &expected_seat, sizeof seat) == 0);
    OA_CHECK(std::memcmp(&info, &expected_info, sizeof info) == 0);
}

/// Checks all seat and player data, including everything left untouched.
void check_seat(const PrepareSeatCase& sample) {
    KingdomsPlayer seat{};
    std::memset(&seat, 0xa5, sizeof seat);
    KingdomsPlayerInfo info{};
    info.colour = sample.info_colour;
    info.version = sample.info_version;
    info.flags_hi = sample.info_flags_hi;

    auto expected_seat = seat;
    auto expected_info = info;
    auto seat_bytes = std::as_writable_bytes(std::span{&expected_seat, 1});
    auto info_bytes = std::as_writable_bytes(std::span{&expected_info, 1});
    for (const auto& change :
         std::span{prepare_seat_changes}.subspan(sample.first_change, sample.change_count)) {
        auto bytes = change.buffer == prepare_seat_seat ? seat_bytes : info_bytes;
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }

    const auto calls = std::span{prepare_seat_calls}.subspan(sample.first_call, sample.call_count);
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls[0].called == prepare_seat_calls_allocate);
    OA_CHECK(calls[0].arguments[0].offset == static_cast<int64_t>(sizeof info));
    OA_CHECK(calls[0].result.buffer == prepare_seat_info);
    OA_CHECK(calls[1].called == prepare_seat_calls_copy_label);
    OA_CHECK(calls[1].arguments[0].buffer == prepare_seat_info);
    OA_CHECK(
        calls[1].arguments[0].offset ==
        static_cast<int64_t>(offsetof(KingdomsPlayerInfo, stored_text))
    );
    OA_CHECK(calls[1].arguments[2].offset == static_cast<int64_t>(sizeof info.stored_text));

    const auto& prepared = oa::kingdoms::app::prepare_seat(seat, info, expected_seat.player_info);
    OA_CHECK(sample.result.buffer == prepare_seat_seat && sample.result.offset == 0);
    OA_CHECK(&prepared == &seat);
    OA_CHECK(std::memcmp(&seat, &expected_seat, sizeof seat) == 0);
    OA_CHECK(std::memcmp(&info, &expected_info, sizeof info) == 0);
}

} // namespace

int main() {
    for (const auto& sample : prepare_seat_cases)
        check_seat(sample);
    for (const auto& sample : seat_status_cases)
        check_status(sample);
    return oa::test::check_exit_status();
}
