// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Empty-seat defaults, retained player fields and the edition's join data.
#include "prepare_seat.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/prepare_seat_test.txt"
};

enum PrepareSeatBuffer : int8_t { prepare_seat_seat, prepare_seat_info };

struct PrepareSeatCase {
    const char* name{};
    oa::test::Ref player{};
    uint8_t info_colour{};
    uint16_t info_version{};
    uint8_t info_flags_hi{};
    oa::test::Ref string_copy{};
    oa::test::Ref result{};
    /// Index into prepare_seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into prepare_seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PrepareSeatCalled : uint8_t { prepare_seat_calls_allocate, prepare_seat_calls_copy_label };

inline const auto& prepare_seat_cases = reference_file.cases<PrepareSeatCase, 1>("prepare_seat");
inline const auto& prepare_seat_changes = reference_file.changes<40>("prepare_seat");
inline const auto& prepare_seat_calls =
    reference_file.calls<PrepareSeatCalled, 3, 2>("prepare_seat");

// clang-format off
enum SeatStatusBuffer : int8_t { seat_status_seat, seat_status_info };

struct SeatStatusCase {
    const char* name{};
    oa::test::Ref player{};
    int32_t controller{};
    oa::test::Ref seat_info{};
    uint8_t seat_status{};
    uint8_t info_role{};
    /// Index into seat_status_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& seat_status_cases = reference_file.cases<SeatStatusCase, 6>("seat_status");
inline const auto& seat_status_changes = reference_file.changes<8>("seat_status");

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
