// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bit streams, traffic counters, seat commands and file transfers during loading.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/base/bytes.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms::netgame::records;

// Reference cases, generated: set vxysvynwhk, 1 case. Do not edit by hand.
enum BitStartBuffer : int8_t { bit_start_writer };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BitStartCase {
    BitStartRef self{};
    BitStartRef writer_storage{};
    /// Index into bit_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BitStartCase bit_start_cases[] = {
    {{bit_start_writer, 0}, {bit_start_writer, 0}, 0, 17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BitStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BitStartChange bit_start_changes[] = {
    {bit_start_writer, 0, 0x00},
    {bit_start_writer, 1, 0x00},
    {bit_start_writer, 2, 0x00},
    {bit_start_writer, 3, 0x00},
    {bit_start_writer, 4, 0x00},
    {bit_start_writer, 5, 0x00},
    {bit_start_writer, 6, 0x00},
    {bit_start_writer, 7, 0x00},
    {bit_start_writer, 8, 0x00},
    {bit_start_writer, 9, 0x01},
    {bit_start_writer, 10, 0x00},
    {bit_start_writer, 11, 0x00},
    {bit_start_writer, 12, 0x10},
    {bit_start_writer, 16, 0x00},
    {bit_start_writer, 17, 0x00},
    {bit_start_writer, 18, 0x00},
    {bit_start_writer, 19, 0x00},
};

// End of reference cases vxysvynwhk.
// Reference cases, generated: set xzkskjpzhv, 3 cases. Do not edit by hand.
enum BitPatchBuffer : int8_t { bit_patch_writer, bit_patch_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitPatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BitPatchCase {
    BitPatchRef self{};
    uint32_t at{};
    uint8_t value{};
    BitPatchRef writer_storage{};
    /// Index into bit_patch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BitPatchCase bit_patch_cases[] = {
    {{bit_patch_writer, 0}, 0u, 42u, {bit_patch_data, 0}, 0, 1},
    {{bit_patch_writer, 0}, 7u, 3u, {bit_patch_data, 0}, 1, 1},
    {{bit_patch_writer, 0}, 1023u, 238u, {bit_patch_data, 0}, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BitPatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BitPatchChange bit_patch_changes[] = {
    {bit_patch_data, 0, 0x2a},
    {bit_patch_data, 7, 0x03},
    {bit_patch_data, 1023, 0xee},
};

// End of reference cases xzkskjpzhv.
// Reference cases, generated: set tymmxzwzmz, 10 cases. Do not edit by hand.
enum BitUnsignedBuffer : int8_t { bit_unsigned_reader, bit_unsigned_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitUnsignedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BitUnsignedCase {
    BitUnsignedRef self{};
    uint32_t width{};
    BitUnsignedRef reader_storage{};
    uint32_t reader_word{};
    uint32_t reader_bit{};
    uint8_t data_bytes_in[12]{};
    uint32_t result{};
    /// Index into bit_unsigned_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BitUnsignedCase bit_unsigned_cases[] = {
    {{bit_unsigned_reader, 0},
     32u,
     {bit_unsigned_data, 0},
     0u,
     0u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     3702319776u,
     0,
     1},
    {{bit_unsigned_reader, 0},
     32u,
     {bit_unsigned_data, 0},
     1u,
     0u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     2131483662u,
     1,
     1},
    {{bit_unsigned_reader, 0},
     5u,
     {bit_unsigned_data, 0},
     0u,
     3u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     20u,
     2,
     1},
    {{bit_unsigned_reader, 0},
     3u,
     {bit_unsigned_data, 0},
     0u,
     29u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     6u,
     3,
     2},
    {{bit_unsigned_reader, 0},
     8u,
     {bit_unsigned_data, 0},
     0u,
     30u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     59u,
     5,
     2},
    {{bit_unsigned_reader, 0},
     32u,
     {bit_unsigned_data, 0},
     1u,
     24u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     2961867647u,
     7,
     1},
    {{bit_unsigned_reader, 0},
     1u,
     {bit_unsigned_data, 0},
     1u,
     1u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     1u,
     8,
     1},
    {{bit_unsigned_reader, 0},
     1u,
     {bit_unsigned_data, 0},
     1u,
     0u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     0u,
     9,
     1},
    {{bit_unsigned_reader, 0},
     18u,
     {bit_unsigned_data, 0},
     1u,
     9u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     230894u,
     10,
     1},
    {{bit_unsigned_reader, 0},
     0u,
     {bit_unsigned_data, 0},
     1u,
     30u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     0u,
     11,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BitUnsignedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BitUnsignedChange bit_unsigned_changes[] = {
    {bit_unsigned_reader, 4, 0x01},
    {bit_unsigned_reader, 4, 0x02},
    {bit_unsigned_reader, 8, 0x08},
    {bit_unsigned_reader, 4, 0x01},
    {bit_unsigned_reader, 8, 0x00},
    {bit_unsigned_reader, 4, 0x01},
    {bit_unsigned_reader, 8, 0x06},
    {bit_unsigned_reader, 4, 0x02},
    {bit_unsigned_reader, 8, 0x02},
    {bit_unsigned_reader, 8, 0x01},
    {bit_unsigned_reader, 8, 0x1b},
};

// End of reference cases tymmxzwzmz.
// Reference cases, generated: set xyhwwpptgm, 9 cases. Do not edit by hand.
enum BitSignedBuffer : int8_t { bit_signed_reader, bit_signed_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitSignedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BitSignedCase {
    BitSignedRef self{};
    uint32_t width{};
    BitSignedRef reader_storage{};
    uint32_t reader_word{};
    uint32_t reader_bit{};
    uint8_t data_bytes_in[12]{};
    uint32_t result{};
    /// Index into bit_signed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BitSignedCase bit_signed_cases[] = {
    {{bit_signed_reader, 0},
     32u,
     {bit_signed_data, 0},
     0u,
     0u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     4294967295u,
     0,
     1},
    {{bit_signed_reader, 0},
     32u,
     {bit_signed_data, 0},
     1u,
     0u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     2131483662u,
     1,
     1},
    {{bit_signed_reader, 0},
     5u,
     {bit_signed_data, 0},
     0u,
     3u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     4294967284u,
     2,
     1},
    {{bit_signed_reader, 0},
     3u,
     {bit_signed_data, 0},
     0u,
     29u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     4294967294u,
     3,
     2},
    {{bit_signed_reader, 0},
     8u,
     {bit_signed_data, 0},
     0u,
     30u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     59u,
     5,
     2},
    {{bit_signed_reader, 0},
     32u,
     {bit_signed_data, 0},
     1u,
     24u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     4294967295u,
     7,
     1},
    {{bit_signed_reader, 0},
     1u,
     {bit_signed_data, 0},
     1u,
     1u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     4294967295u,
     8,
     1},
    {{bit_signed_reader, 0},
     1u,
     {bit_signed_data, 0},
     1u,
     0u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     0u,
     9,
     1},
    {{bit_signed_reader, 0},
     18u,
     {bit_signed_data, 0},
     1u,
     9u,
     {160u, 234u, 172u, 220u, 14u, 220u, 11u, 127u, 131u, 138u, 176u, 35u},
     4294936046u,
     10,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BitSignedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BitSignedChange bit_signed_changes[] = {
    {bit_signed_reader, 4, 0x01},
    {bit_signed_reader, 4, 0x02},
    {bit_signed_reader, 8, 0x08},
    {bit_signed_reader, 4, 0x01},
    {bit_signed_reader, 8, 0x00},
    {bit_signed_reader, 4, 0x01},
    {bit_signed_reader, 8, 0x06},
    {bit_signed_reader, 4, 0x02},
    {bit_signed_reader, 8, 0x02},
    {bit_signed_reader, 8, 0x01},
    {bit_signed_reader, 8, 0x1b},
};

// End of reference cases xyhwwpptgm.
// Reference cases, generated: set rtyjpgmtqx, 1 case. Do not edit by hand.
enum TrafficResetBuffer : int8_t { traffic_reset_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TrafficResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TrafficResetCase {
    uint32_t game_tick{};
    TrafficResetRef match{};
    uint32_t stamp{};
    uint32_t compressed{};
    uint32_t received_bytes{};
    uint32_t received_datagrams{};
    uint32_t sent_bytes{};
    uint32_t sent_datagrams{};
    uint32_t received_records{};
    uint32_t sent_records{};
    uint32_t inbound{};
    uint32_t outbound{};
    uint32_t in_reserved_records{};
    uint32_t in_unused_records{};
    uint32_t in_first_records{};
    uint32_t in_conversion_records{};
    uint32_t in_names_records{};
    uint32_t in_transfer_records{};
    uint32_t out_reserved_records{};
    uint32_t out_unused_records{};
    uint32_t out_first_records{};
    uint32_t out_conversion_records{};
    uint32_t out_names_records{};
    uint32_t out_transfer_records{};
    uint32_t in_reserved_bytes{};
    uint32_t in_unused_bytes{};
    uint32_t in_first_bytes{};
    uint32_t in_conversion_bytes{};
    uint32_t in_names_bytes{};
    uint32_t in_transfer_bytes{};
    uint32_t out_reserved_bytes{};
    uint32_t out_unused_bytes{};
    uint32_t out_first_bytes{};
    uint32_t out_conversion_bytes{};
    uint32_t out_names_bytes{};
    uint32_t out_transfer_bytes{};
    bool stamp_written{};
    uint32_t stamp_after{};
    bool compressed_written{};
    uint32_t compressed_after{};
    bool received_bytes_written{};
    uint32_t received_bytes_after{};
    bool received_datagrams_written{};
    uint32_t received_datagrams_after{};
    bool sent_bytes_written{};
    uint32_t sent_bytes_after{};
    bool sent_datagrams_written{};
    uint32_t sent_datagrams_after{};
    bool received_records_written{};
    uint32_t received_records_after{};
    bool sent_records_written{};
    uint32_t sent_records_after{};
    bool inbound_written{};
    uint32_t inbound_after{};
    bool outbound_written{};
    uint32_t outbound_after{};
    bool in_reserved_records_written{};
    uint32_t in_reserved_records_after{};
    bool in_unused_records_written{};
    uint32_t in_unused_records_after{};
    bool in_first_records_written{};
    uint32_t in_first_records_after{};
    bool in_conversion_records_written{};
    uint32_t in_conversion_records_after{};
    bool in_names_records_written{};
    uint32_t in_names_records_after{};
    bool in_transfer_records_written{};
    uint32_t in_transfer_records_after{};
    bool out_reserved_records_written{};
    uint32_t out_reserved_records_after{};
    bool out_unused_records_written{};
    uint32_t out_unused_records_after{};
    bool out_first_records_written{};
    uint32_t out_first_records_after{};
    bool out_conversion_records_written{};
    uint32_t out_conversion_records_after{};
    bool out_names_records_written{};
    uint32_t out_names_records_after{};
    bool out_transfer_records_written{};
    uint32_t out_transfer_records_after{};
    bool in_reserved_bytes_written{};
    uint32_t in_reserved_bytes_after{};
    bool in_unused_bytes_written{};
    uint32_t in_unused_bytes_after{};
    bool in_first_bytes_written{};
    uint32_t in_first_bytes_after{};
    bool in_conversion_bytes_written{};
    uint32_t in_conversion_bytes_after{};
    bool in_names_bytes_written{};
    uint32_t in_names_bytes_after{};
    bool in_transfer_bytes_written{};
    uint32_t in_transfer_bytes_after{};
    bool out_reserved_bytes_written{};
    uint32_t out_reserved_bytes_after{};
    bool out_unused_bytes_written{};
    uint32_t out_unused_bytes_after{};
    bool out_first_bytes_written{};
    uint32_t out_first_bytes_after{};
    bool out_conversion_bytes_written{};
    uint32_t out_conversion_bytes_after{};
    bool out_names_bytes_written{};
    uint32_t out_names_bytes_after{};
    bool out_transfer_bytes_written{};
    uint32_t out_transfer_bytes_after{};
};

inline constexpr TrafficResetCase traffic_reset_cases[] = {
    {1717171u,    {traffic_reset_game, 0},
     99u,         88u,
     14u,         15u,
     16u,         17u,
     18u,         19u,
     20u,         21u,
     0u,          1u,
     4294967280u, 19u,
     45u,         46u,
     4u,          5u,
     4294967280u, 23u,
     49u,         50u,
     1u,          2u,
     4294967280u, 20u,
     46u,         47u,
     5u,          6u,
     4294967280u, 24u,
     50u,         51u,
     true,        1717171u,
     false,       0,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     false,       0,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     false,       0,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     false,       0,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     false,       0,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u,
     true,        0u},
};

// End of reference cases rtyjpgmtqx.
// Reference cases, generated: set hmzpjgpypn, 8 cases. Do not edit by hand.
struct TrafficRecordCase {
    uint8_t tag{};
    uint32_t size{};
    uint32_t direction{};
    uint32_t received_records{};
    uint32_t sent_records{};
    uint32_t inbound{};
    uint32_t outbound{};
    uint32_t in_reserved_records{};
    uint32_t in_unused_records{};
    uint32_t in_first_records{};
    uint32_t in_conversion_records{};
    uint32_t in_names_records{};
    uint32_t in_transfer_records{};
    uint32_t out_reserved_records{};
    uint32_t out_unused_records{};
    uint32_t out_first_records{};
    uint32_t out_conversion_records{};
    uint32_t out_names_records{};
    uint32_t out_transfer_records{};
    uint32_t in_reserved_bytes{};
    uint32_t in_unused_bytes{};
    uint32_t in_first_bytes{};
    uint32_t in_conversion_bytes{};
    uint32_t in_names_bytes{};
    uint32_t in_transfer_bytes{};
    uint32_t out_reserved_bytes{};
    uint32_t out_unused_bytes{};
    uint32_t out_first_bytes{};
    uint32_t out_conversion_bytes{};
    uint32_t out_names_bytes{};
    uint32_t out_transfer_bytes{};
    bool received_records_written{};
    uint32_t received_records_after{};
    bool sent_records_written{};
    uint32_t sent_records_after{};
    bool inbound_written{};
    uint32_t inbound_after{};
    bool outbound_written{};
    uint32_t outbound_after{};
    bool in_reserved_records_written{};
    uint32_t in_reserved_records_after{};
    bool in_unused_records_written{};
    uint32_t in_unused_records_after{};
    bool in_first_records_written{};
    uint32_t in_first_records_after{};
    bool in_conversion_records_written{};
    uint32_t in_conversion_records_after{};
    bool in_names_records_written{};
    uint32_t in_names_records_after{};
    bool in_transfer_records_written{};
    uint32_t in_transfer_records_after{};
    bool out_reserved_records_written{};
    uint32_t out_reserved_records_after{};
    bool out_unused_records_written{};
    uint32_t out_unused_records_after{};
    bool out_first_records_written{};
    uint32_t out_first_records_after{};
    bool out_conversion_records_written{};
    uint32_t out_conversion_records_after{};
    bool out_names_records_written{};
    uint32_t out_names_records_after{};
    bool out_transfer_records_written{};
    uint32_t out_transfer_records_after{};
    bool in_reserved_bytes_written{};
    uint32_t in_reserved_bytes_after{};
    bool in_unused_bytes_written{};
    uint32_t in_unused_bytes_after{};
    bool in_first_bytes_written{};
    uint32_t in_first_bytes_after{};
    bool in_conversion_bytes_written{};
    uint32_t in_conversion_bytes_after{};
    bool in_names_bytes_written{};
    uint32_t in_names_bytes_after{};
    bool in_transfer_bytes_written{};
    uint32_t in_transfer_bytes_after{};
    bool out_reserved_bytes_written{};
    uint32_t out_reserved_bytes_after{};
    bool out_unused_bytes_written{};
    uint32_t out_unused_bytes_after{};
    bool out_first_bytes_written{};
    uint32_t out_first_bytes_after{};
    bool out_conversion_bytes_written{};
    uint32_t out_conversion_bytes_after{};
    bool out_names_bytes_written{};
    uint32_t out_names_bytes_after{};
    bool out_transfer_bytes_written{};
    uint32_t out_transfer_bytes_after{};
};

inline constexpr TrafficRecordCase traffic_record_cases[] = {
    {1u,   1u,    0u, 4294967295u, 115u, 116u,  117u, 0u,    1u, 4294967280u, 19u, 45u,
     46u,  4u,    5u, 4294967280u, 23u,  49u,   50u,  1u,    2u, 4294967280u, 20u, 46u,
     47u,  5u,    6u, 4294967280u, 24u,  50u,   51u,  true,  0u, false,       0,   true,
     117u, false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0},
    {2u,   145u,  0u, 4294967295u, 115u, 116u,  117u, 0u,    1u,          4294967280u, 19u, 45u,
     46u,  4u,    5u, 4294967280u, 23u,  49u,   50u,  1u,    2u,          4294967280u, 20u, 46u,
     47u,  5u,    6u, 4294967280u, 24u,  50u,   51u,  true,  0u,          false,       0,   true,
     261u, false, 0,  false,       0,    false, 0,    true,  4294967281u, false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,           false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    true,  129u,        false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,           false,       0,   false,
     0,    false, 0},
    {2u,  31u,   1u,   4294967295u, 115u, 116u,  117u, 0u,    1u,          4294967280u, 19u,  45u,
     46u, 4u,    5u,   4294967280u, 23u,  49u,   50u,  1u,    2u,          4294967280u, 20u,  46u,
     47u, 5u,    6u,   4294967280u, 24u,  50u,   51u,  false, 0,           true,        116u, false,
     0,   true,  148u, false,       0,    false, 0,    false, 0,           false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    true,  4294967281u, false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,           false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    true,  15u,         false,       0,    false,
     0,   false, 0},
    {19u, 24u,   1u,   4294967295u, 115u, 116u,  117u, 0u,    1u, 4294967280u, 19u,  45u,
     46u, 4u,    5u,   4294967280u, 23u,  49u,   50u,  1u,    2u, 4294967280u, 20u,  46u,
     47u, 5u,    6u,   4294967280u, 24u,  50u,   51u,  false, 0,  true,        116u, false,
     0,   true,  141u, false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  true,        24u,  false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  true,        48u,  false,
     0,   false, 0},
    {45u,  27u,   0u, 4294967295u, 115u, 116u,  117u, 0u,    1u, 4294967280u, 19u, 45u,
     46u,  4u,    5u, 4294967280u, 23u,  49u,   50u,  1u,    2u, 4294967280u, 20u, 46u,
     47u,  5u,    6u, 4294967280u, 24u,  50u,   51u,  true,  0u, false,       0,   true,
     143u, false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   true,
     46u,  false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   true,
     73u,  false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0},
    {46u, 521u,  1u,   4294967295u, 115u, 116u,  117u, 0u,    1u, 4294967280u, 19u,  45u,
     46u, 4u,    5u,   4294967280u, 23u,  49u,   50u,  1u,    2u, 4294967280u, 20u,  46u,
     47u, 5u,    6u,   4294967280u, 24u,  50u,   51u,  false, 0,  true,        116u, false,
     0,   true,  638u, false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   true,  51u,  false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   true,  572u},
    {47u, 12u,   1u,   4294967295u, 115u, 116u,  117u, 0u,    1u, 4294967280u, 19u,  45u,
     46u, 4u,    5u,   4294967280u, 23u,  49u,   50u,  1u,    2u, 4294967280u, 20u,  46u,
     47u, 5u,    6u,   4294967280u, 24u,  50u,   51u,  false, 0,  true,        116u, false,
     0,   true,  129u, false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0,    false,       0,    false, 0,    false, 0,  false,       0,    false,
     0,   false, 0},
    {255u, 0u,    0u, 4294967295u, 115u, 116u,  117u, 0u,    1u, 4294967280u, 19u, 45u,
     46u,  4u,    5u, 4294967280u, 23u,  49u,   50u,  1u,    2u, 4294967280u, 20u, 46u,
     47u,  5u,    6u, 4294967280u, 24u,  50u,   51u,  true,  0u, false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0,  false,       0,    false, 0,    false, 0,  false,       0,   false,
     0,    false, 0},
};

// End of reference cases hmzpjgpypn.
// Reference cases, generated: set xthtzvqrmp, 1 case. Do not edit by hand.
struct TrafficSumCase {
    uint32_t in_reserved_records{};
    uint32_t in_unused_records{};
    uint32_t in_first_records{};
    uint32_t in_conversion_records{};
    uint32_t in_names_records{};
    uint32_t in_transfer_records{};
    uint32_t out_reserved_records{};
    uint32_t out_unused_records{};
    uint32_t out_first_records{};
    uint32_t out_conversion_records{};
    uint32_t out_names_records{};
    uint32_t out_transfer_records{};
    uint32_t in_reserved_bytes{};
    uint32_t in_unused_bytes{};
    uint32_t in_first_bytes{};
    uint32_t in_conversion_bytes{};
    uint32_t in_names_bytes{};
    uint32_t in_transfer_bytes{};
    uint32_t out_reserved_bytes{};
    uint32_t out_unused_bytes{};
    uint32_t out_first_bytes{};
    uint32_t out_conversion_bytes{};
    uint32_t out_names_bytes{};
    uint32_t out_transfer_bytes{};
    bool in_reserved_records_written{};
    uint32_t in_reserved_records_after{};
    bool in_unused_records_written{};
    uint32_t in_unused_records_after{};
    bool in_first_records_written{};
    uint32_t in_first_records_after{};
    bool in_conversion_records_written{};
    uint32_t in_conversion_records_after{};
    bool in_names_records_written{};
    uint32_t in_names_records_after{};
    bool in_transfer_records_written{};
    uint32_t in_transfer_records_after{};
    bool out_reserved_records_written{};
    uint32_t out_reserved_records_after{};
    bool out_unused_records_written{};
    uint32_t out_unused_records_after{};
    bool out_first_records_written{};
    uint32_t out_first_records_after{};
    bool out_conversion_records_written{};
    uint32_t out_conversion_records_after{};
    bool out_names_records_written{};
    uint32_t out_names_records_after{};
    bool out_transfer_records_written{};
    uint32_t out_transfer_records_after{};
    bool in_reserved_bytes_written{};
    uint32_t in_reserved_bytes_after{};
    bool in_unused_bytes_written{};
    uint32_t in_unused_bytes_after{};
    bool in_first_bytes_written{};
    uint32_t in_first_bytes_after{};
    bool in_conversion_bytes_written{};
    uint32_t in_conversion_bytes_after{};
    bool in_names_bytes_written{};
    uint32_t in_names_bytes_after{};
    bool in_transfer_bytes_written{};
    uint32_t in_transfer_bytes_after{};
    bool out_reserved_bytes_written{};
    uint32_t out_reserved_bytes_after{};
    bool out_unused_bytes_written{};
    uint32_t out_unused_bytes_after{};
    bool out_first_bytes_written{};
    uint32_t out_first_bytes_after{};
    bool out_conversion_bytes_written{};
    uint32_t out_conversion_bytes_after{};
    bool out_names_bytes_written{};
    uint32_t out_names_bytes_after{};
    bool out_transfer_bytes_written{};
    uint32_t out_transfer_bytes_after{};
};

inline constexpr TrafficSumCase traffic_sum_cases[] = {
    {0u,    1u, 4294967280u, 19u, 45u,   46u, 4u,    5u, 4294967280u, 23u, 49u,   50u,
     1u,    2u, 4294967280u, 20u, 46u,   47u, 5u,    6u, 4294967280u, 24u, 50u,   51u,
     false, 0,  false,       0,   false, 0,   false, 0,  false,       0,   false, 0,
     false, 0,  false,       0,   false, 0,   false, 0,  false,       0,   false, 0,
     false, 0,  false,       0,   false, 0,   false, 0,  false,       0,   false, 0,
     false, 0,  false,       0,   false, 0,   false, 0,  false,       0,   false, 0},
};

// End of reference cases xthtzvqrmp.
// Reference cases, generated: set hvpmtvthgv, 11 cases. Do not edit by hand.
enum PacketRatesBuffer : int8_t { packet_rates_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PacketRatesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PacketRatesCase {
    PacketRatesRef dest{};
    uint32_t sample_time{};
    uint32_t sampled_received_datagrams{};
    uint32_t received_datagram_rate{};
    uint32_t sampled_sent_datagrams{};
    uint32_t sent_datagram_rate{};
    uint32_t sampled_received_bytes{};
    uint32_t received_rate{};
    uint32_t sampled_sent_bytes{};
    uint32_t sent_rate{};
    uint32_t condensed_percent{};
    uint32_t in_count_rate{};
    uint32_t out_count_rate{};
    uint32_t sampled_in_count{};
    uint32_t sampled_out_count{};
    uint32_t sampled_inbound{};
    uint32_t sampled_outbound{};
    uint32_t in_rate{};
    uint32_t out_rate{};
    uint32_t sampled_condensed_bytes{};
    uint32_t received_bytes{};
    uint32_t received_datagrams{};
    uint32_t sent_bytes{};
    uint32_t sent_datagrams{};
    uint32_t received_records{};
    uint32_t sent_records{};
    uint32_t inbound{};
    uint32_t outbound{};
    uint32_t compressed{};
    bool sample_time_written{};
    uint32_t sample_time_after{};
    bool sampled_received_datagrams_written{};
    uint32_t sampled_received_datagrams_after{};
    bool received_datagram_rate_written{};
    uint32_t received_datagram_rate_after{};
    bool sampled_sent_datagrams_written{};
    uint32_t sampled_sent_datagrams_after{};
    bool sent_datagram_rate_written{};
    uint32_t sent_datagram_rate_after{};
    bool sampled_received_bytes_written{};
    uint32_t sampled_received_bytes_after{};
    bool received_rate_written{};
    uint32_t received_rate_after{};
    bool sampled_sent_bytes_written{};
    uint32_t sampled_sent_bytes_after{};
    bool sent_rate_written{};
    uint32_t sent_rate_after{};
    bool condensed_percent_written{};
    uint32_t condensed_percent_after{};
    bool in_count_rate_written{};
    uint32_t in_count_rate_after{};
    bool out_count_rate_written{};
    uint32_t out_count_rate_after{};
    bool sampled_in_count_written{};
    uint32_t sampled_in_count_after{};
    bool sampled_out_count_written{};
    uint32_t sampled_out_count_after{};
    bool sampled_inbound_written{};
    uint32_t sampled_inbound_after{};
    bool sampled_outbound_written{};
    uint32_t sampled_outbound_after{};
    bool in_rate_written{};
    uint32_t in_rate_after{};
    bool out_rate_written{};
    uint32_t out_rate_after{};
    bool sampled_condensed_bytes_written{};
    uint32_t sampled_condensed_bytes_after{};
    /// Index into packet_rates_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into packet_rates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PacketRatesCase packet_rates_cases[] = {
    {{packet_rates_line, 0},
     71u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     841u,
     900u,
     961u,
     1024u,
     256u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     62,
     0,
     1},
    {{packet_rates_line, 0},
     70u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     841u,
     900u,
     961u,
     1024u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     670u,
     true,
     784u,
     true,
     776u,
     true,
     625u,
     true,
     615u,
     true,
     729u,
     true,
     717u,
     true,
     74u,
     true,
     824u,
     true,
     824u,
     true,
     841u,
     true,
     900u,
     true,
     961u,
     true,
     1024u,
     true,
     942u,
     true,
     1004u,
     true,
     256u,
     62,
     62,
     1,
     1},
    {{packet_rates_line, 0},
     69u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     841u,
     900u,
     961u,
     1024u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     648u,
     true,
     784u,
     true,
     750u,
     true,
     625u,
     true,
     595u,
     true,
     729u,
     true,
     693u,
     true,
     74u,
     true,
     797u,
     true,
     797u,
     true,
     841u,
     true,
     900u,
     true,
     961u,
     true,
     1024u,
     true,
     911u,
     true,
     971u,
     true,
     256u,
     124,
     62,
     2,
     1},
    {{packet_rates_line, 0},
     4294967292u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     18u,
     900u,
     961u,
     5u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     193u,
     true,
     784u,
     true,
     223u,
     true,
     625u,
     true,
     177u,
     true,
     729u,
     true,
     206u,
     true,
     0u,
     true,
     1u,
     true,
     1u,
     true,
     18u,
     true,
     900u,
     true,
     961u,
     true,
     5u,
     true,
     271u,
     true,
     41297758u,
     true,
     256u,
     186,
     65,
     3,
     1},
    {{packet_rates_line, 0},
     0u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     17u,
     900u,
     961u,
     25u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     201u,
     true,
     784u,
     true,
     232u,
     true,
     625u,
     true,
     184u,
     true,
     729u,
     true,
     215u,
     true,
     4294962316u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     true,
     900u,
     true,
     961u,
     true,
     25u,
     true,
     282u,
     true,
     1u,
     true,
     256u,
     251,
     64,
     4,
     1},
    {{packet_rates_line, 0},
     100u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     0u,
     900u,
     961u,
     1024u,
     256u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     315,
     62,
     5,
     1},
    {{packet_rates_line, 0},
     20u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     2147483667u,
     900u,
     4294967059u,
     2147483679u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     251u,
     true,
     784u,
     true,
     291u,
     true,
     625u,
     true,
     230u,
     true,
     729u,
     true,
     268u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     2147483667u,
     true,
     900u,
     true,
     4294967059u,
     true,
     2147483679u,
     true,
     53686995u,
     true,
     4u,
     true,
     256u,
     377,
     65,
     6,
     1},
    {{packet_rates_line, 0},
     10u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     19u,
     900u,
     961u,
     200u,
     40000002u,
     true,
     100u,
     true,
     676u,
     true,
     223u,
     true,
     784u,
     true,
     258u,
     true,
     625u,
     true,
     205u,
     true,
     729u,
     true,
     239u,
     true,
     1638807u,
     true,
     1u,
     true,
     1u,
     true,
     19u,
     true,
     900u,
     true,
     961u,
     true,
     200u,
     true,
     314u,
     true,
     60u,
     true,
     40000002u,
     442,
     66,
     7,
     1},
    {{packet_rates_line, 0},
     70u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     841u,
     900u,
     961u,
     26u,
     30u,
     true,
     100u,
     true,
     676u,
     true,
     670u,
     true,
     784u,
     true,
     776u,
     true,
     625u,
     true,
     615u,
     true,
     729u,
     true,
     717u,
     true,
     4294966930u,
     true,
     824u,
     true,
     824u,
     true,
     841u,
     true,
     900u,
     true,
     961u,
     true,
     26u,
     true,
     942u,
     true,
     6u,
     true,
     30u,
     508,
     63,
     8,
     1},
    {{packet_rates_line, 0},
     70u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     18u,
     900u,
     961u,
     20u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     670u,
     true,
     784u,
     true,
     776u,
     true,
     625u,
     true,
     615u,
     true,
     729u,
     true,
     717u,
     true,
     0u,
     true,
     1u,
     true,
     1u,
     true,
     18u,
     true,
     900u,
     true,
     961u,
     false,
     0,
     true,
     942u,
     true,
     0u,
     true,
     256u,
     571,
     62,
     9,
     1},
    {{packet_rates_line, 0},
     70u,
     6u,
     7u,
     8u,
     9u,
     10u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     18u,
     19u,
     20u,
     21u,
     22u,
     2u,
     625u,
     676u,
     729u,
     784u,
     2147483665u,
     900u,
     961u,
     21u,
     256u,
     true,
     100u,
     true,
     676u,
     true,
     670u,
     true,
     784u,
     true,
     776u,
     true,
     625u,
     true,
     615u,
     true,
     729u,
     true,
     717u,
     true,
     4294941996u,
     true,
     0u,
     true,
     0u,
     true,
     2147483665u,
     true,
     900u,
     true,
     961u,
     true,
     21u,
     true,
     942u,
     true,
     1u,
     true,
     256u,
     633,
     65,
     10,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PacketRatesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PacketRatesChange packet_rates_changes[] = {
    {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},
    {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x20},  {packet_rates_line, 5, 0x31},
    {packet_rates_line, 6, 0x36},  {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x20},
    {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x20}, {packet_rates_line, 11, 0x32},
    {packet_rates_line, 12, 0x32}, {packet_rates_line, 13, 0x20}, {packet_rates_line, 14, 0x70},
    {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d}, {packet_rates_line, 17, 0x20},
    {packet_rates_line, 18, 0x20}, {packet_rates_line, 19, 0x31}, {packet_rates_line, 20, 0x35},
    {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20}, {packet_rates_line, 23, 0x20},
    {packet_rates_line, 24, 0x20}, {packet_rates_line, 25, 0x32}, {packet_rates_line, 26, 0x31},
    {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28}, {packet_rates_line, 29, 0x53},
    {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x20}, {packet_rates_line, 32, 0x20},
    {packet_rates_line, 33, 0x39}, {packet_rates_line, 34, 0x2f}, {packet_rates_line, 35, 0x20},
    {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x20}, {packet_rates_line, 38, 0x31},
    {packet_rates_line, 39, 0x33}, {packet_rates_line, 40, 0x2c}, {packet_rates_line, 41, 0x20},
    {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d}, {packet_rates_line, 44, 0x20},
    {packet_rates_line, 45, 0x20}, {packet_rates_line, 46, 0x37}, {packet_rates_line, 47, 0x2f},
    {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20}, {packet_rates_line, 50, 0x20},
    {packet_rates_line, 51, 0x31}, {packet_rates_line, 52, 0x31}, {packet_rates_line, 53, 0x29},
    {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43}, {packet_rates_line, 56, 0x3d},
    {packet_rates_line, 57, 0x20}, {packet_rates_line, 58, 0x31}, {packet_rates_line, 59, 0x34},
    {packet_rates_line, 60, 0x25}, {packet_rates_line, 61, 0x00}, {packet_rates_line, 0, 0x70},
    {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},
    {packet_rates_line, 4, 0x38},  {packet_rates_line, 5, 0x32},  {packet_rates_line, 6, 0x34},
    {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x31},
    {packet_rates_line, 10, 0x30}, {packet_rates_line, 11, 0x30}, {packet_rates_line, 12, 0x34},
    {packet_rates_line, 13, 0x20}, {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52},
    {packet_rates_line, 16, 0x3d}, {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x38},
    {packet_rates_line, 19, 0x32}, {packet_rates_line, 20, 0x34}, {packet_rates_line, 21, 0x2f},
    {packet_rates_line, 22, 0x20}, {packet_rates_line, 23, 0x20}, {packet_rates_line, 24, 0x39},
    {packet_rates_line, 25, 0x34}, {packet_rates_line, 26, 0x32}, {packet_rates_line, 27, 0x20},
    {packet_rates_line, 28, 0x28}, {packet_rates_line, 29, 0x53}, {packet_rates_line, 30, 0x3d},
    {packet_rates_line, 31, 0x37}, {packet_rates_line, 32, 0x37}, {packet_rates_line, 33, 0x36},
    {packet_rates_line, 34, 0x2f}, {packet_rates_line, 35, 0x20}, {packet_rates_line, 36, 0x20},
    {packet_rates_line, 37, 0x37}, {packet_rates_line, 38, 0x31}, {packet_rates_line, 39, 0x37},
    {packet_rates_line, 40, 0x2c}, {packet_rates_line, 41, 0x20}, {packet_rates_line, 42, 0x52},
    {packet_rates_line, 43, 0x3d}, {packet_rates_line, 44, 0x36}, {packet_rates_line, 45, 0x37},
    {packet_rates_line, 46, 0x30}, {packet_rates_line, 47, 0x2f}, {packet_rates_line, 48, 0x20},
    {packet_rates_line, 49, 0x20}, {packet_rates_line, 50, 0x36}, {packet_rates_line, 51, 0x31},
    {packet_rates_line, 52, 0x35}, {packet_rates_line, 53, 0x29}, {packet_rates_line, 54, 0x20},
    {packet_rates_line, 55, 0x43}, {packet_rates_line, 56, 0x3d}, {packet_rates_line, 57, 0x20},
    {packet_rates_line, 58, 0x37}, {packet_rates_line, 59, 0x34}, {packet_rates_line, 60, 0x25},
    {packet_rates_line, 61, 0x00}, {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},
    {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x37},
    {packet_rates_line, 5, 0x39},  {packet_rates_line, 6, 0x37},  {packet_rates_line, 7, 0x2f},
    {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x39},
    {packet_rates_line, 11, 0x37}, {packet_rates_line, 12, 0x31}, {packet_rates_line, 13, 0x20},
    {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d},
    {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x37}, {packet_rates_line, 19, 0x39},
    {packet_rates_line, 20, 0x37}, {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20},
    {packet_rates_line, 23, 0x20}, {packet_rates_line, 24, 0x39}, {packet_rates_line, 25, 0x31},
    {packet_rates_line, 26, 0x31}, {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28},
    {packet_rates_line, 29, 0x53}, {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x37},
    {packet_rates_line, 32, 0x35}, {packet_rates_line, 33, 0x30}, {packet_rates_line, 34, 0x2f},
    {packet_rates_line, 35, 0x20}, {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x36},
    {packet_rates_line, 38, 0x39}, {packet_rates_line, 39, 0x33}, {packet_rates_line, 40, 0x2c},
    {packet_rates_line, 41, 0x20}, {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d},
    {packet_rates_line, 44, 0x36}, {packet_rates_line, 45, 0x34}, {packet_rates_line, 46, 0x38},
    {packet_rates_line, 47, 0x2f}, {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20},
    {packet_rates_line, 50, 0x35}, {packet_rates_line, 51, 0x39}, {packet_rates_line, 52, 0x35},
    {packet_rates_line, 53, 0x29}, {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43},
    {packet_rates_line, 56, 0x3d}, {packet_rates_line, 57, 0x20}, {packet_rates_line, 58, 0x37},
    {packet_rates_line, 59, 0x34}, {packet_rates_line, 60, 0x25}, {packet_rates_line, 61, 0x00},
    {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},
    {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x20},  {packet_rates_line, 5, 0x20},
    {packet_rates_line, 6, 0x31},  {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x34},
    {packet_rates_line, 9, 0x31},  {packet_rates_line, 10, 0x32}, {packet_rates_line, 11, 0x39},
    {packet_rates_line, 12, 0x37}, {packet_rates_line, 13, 0x37}, {packet_rates_line, 14, 0x35},
    {packet_rates_line, 15, 0x38}, {packet_rates_line, 16, 0x20}, {packet_rates_line, 17, 0x70},
    {packet_rates_line, 18, 0x52}, {packet_rates_line, 19, 0x3d}, {packet_rates_line, 20, 0x20},
    {packet_rates_line, 21, 0x20}, {packet_rates_line, 22, 0x20}, {packet_rates_line, 23, 0x31},
    {packet_rates_line, 24, 0x2f}, {packet_rates_line, 25, 0x20}, {packet_rates_line, 26, 0x20},
    {packet_rates_line, 27, 0x32}, {packet_rates_line, 28, 0x37}, {packet_rates_line, 29, 0x31},
    {packet_rates_line, 30, 0x20}, {packet_rates_line, 31, 0x28}, {packet_rates_line, 32, 0x53},
    {packet_rates_line, 33, 0x3d}, {packet_rates_line, 34, 0x32}, {packet_rates_line, 35, 0x32},
    {packet_rates_line, 36, 0x33}, {packet_rates_line, 37, 0x2f}, {packet_rates_line, 38, 0x20},
    {packet_rates_line, 39, 0x20}, {packet_rates_line, 40, 0x32}, {packet_rates_line, 41, 0x30},
    {packet_rates_line, 42, 0x36}, {packet_rates_line, 43, 0x2c}, {packet_rates_line, 44, 0x20},
    {packet_rates_line, 45, 0x52}, {packet_rates_line, 46, 0x3d}, {packet_rates_line, 47, 0x31},
    {packet_rates_line, 48, 0x39}, {packet_rates_line, 49, 0x33}, {packet_rates_line, 50, 0x2f},
    {packet_rates_line, 51, 0x20}, {packet_rates_line, 52, 0x20}, {packet_rates_line, 53, 0x31},
    {packet_rates_line, 54, 0x37}, {packet_rates_line, 55, 0x37}, {packet_rates_line, 56, 0x29},
    {packet_rates_line, 57, 0x20}, {packet_rates_line, 58, 0x43}, {packet_rates_line, 59, 0x3d},
    {packet_rates_line, 60, 0x20}, {packet_rates_line, 61, 0x20}, {packet_rates_line, 62, 0x30},
    {packet_rates_line, 63, 0x25}, {packet_rates_line, 64, 0x00}, {packet_rates_line, 0, 0x70},
    {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},
    {packet_rates_line, 4, 0x20},  {packet_rates_line, 5, 0x20},  {packet_rates_line, 6, 0x30},
    {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x20},
    {packet_rates_line, 10, 0x20}, {packet_rates_line, 11, 0x20}, {packet_rates_line, 12, 0x31},
    {packet_rates_line, 13, 0x20}, {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52},
    {packet_rates_line, 16, 0x3d}, {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x20},
    {packet_rates_line, 19, 0x20}, {packet_rates_line, 20, 0x30}, {packet_rates_line, 21, 0x2f},
    {packet_rates_line, 22, 0x20}, {packet_rates_line, 23, 0x20}, {packet_rates_line, 24, 0x32},
    {packet_rates_line, 25, 0x38}, {packet_rates_line, 26, 0x32}, {packet_rates_line, 27, 0x20},
    {packet_rates_line, 28, 0x28}, {packet_rates_line, 29, 0x53}, {packet_rates_line, 30, 0x3d},
    {packet_rates_line, 31, 0x32}, {packet_rates_line, 32, 0x33}, {packet_rates_line, 33, 0x32},
    {packet_rates_line, 34, 0x2f}, {packet_rates_line, 35, 0x20}, {packet_rates_line, 36, 0x20},
    {packet_rates_line, 37, 0x32}, {packet_rates_line, 38, 0x31}, {packet_rates_line, 39, 0x35},
    {packet_rates_line, 40, 0x2c}, {packet_rates_line, 41, 0x20}, {packet_rates_line, 42, 0x52},
    {packet_rates_line, 43, 0x3d}, {packet_rates_line, 44, 0x32}, {packet_rates_line, 45, 0x30},
    {packet_rates_line, 46, 0x31}, {packet_rates_line, 47, 0x2f}, {packet_rates_line, 48, 0x20},
    {packet_rates_line, 49, 0x20}, {packet_rates_line, 50, 0x31}, {packet_rates_line, 51, 0x38},
    {packet_rates_line, 52, 0x34}, {packet_rates_line, 53, 0x29}, {packet_rates_line, 54, 0x20},
    {packet_rates_line, 55, 0x43}, {packet_rates_line, 56, 0x3d}, {packet_rates_line, 57, 0x2d},
    {packet_rates_line, 58, 0x34}, {packet_rates_line, 59, 0x39}, {packet_rates_line, 60, 0x38},
    {packet_rates_line, 61, 0x30}, {packet_rates_line, 62, 0x25}, {packet_rates_line, 63, 0x00},
    {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},
    {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x20},  {packet_rates_line, 5, 0x31},
    {packet_rates_line, 6, 0x36},  {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x20},
    {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x20}, {packet_rates_line, 11, 0x32},
    {packet_rates_line, 12, 0x32}, {packet_rates_line, 13, 0x20}, {packet_rates_line, 14, 0x70},
    {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d}, {packet_rates_line, 17, 0x20},
    {packet_rates_line, 18, 0x20}, {packet_rates_line, 19, 0x31}, {packet_rates_line, 20, 0x35},
    {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20}, {packet_rates_line, 23, 0x20},
    {packet_rates_line, 24, 0x20}, {packet_rates_line, 25, 0x32}, {packet_rates_line, 26, 0x31},
    {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28}, {packet_rates_line, 29, 0x53},
    {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x20}, {packet_rates_line, 32, 0x20},
    {packet_rates_line, 33, 0x39}, {packet_rates_line, 34, 0x2f}, {packet_rates_line, 35, 0x20},
    {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x20}, {packet_rates_line, 38, 0x31},
    {packet_rates_line, 39, 0x33}, {packet_rates_line, 40, 0x2c}, {packet_rates_line, 41, 0x20},
    {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d}, {packet_rates_line, 44, 0x20},
    {packet_rates_line, 45, 0x20}, {packet_rates_line, 46, 0x37}, {packet_rates_line, 47, 0x2f},
    {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20}, {packet_rates_line, 50, 0x20},
    {packet_rates_line, 51, 0x31}, {packet_rates_line, 52, 0x31}, {packet_rates_line, 53, 0x29},
    {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43}, {packet_rates_line, 56, 0x3d},
    {packet_rates_line, 57, 0x20}, {packet_rates_line, 58, 0x31}, {packet_rates_line, 59, 0x34},
    {packet_rates_line, 60, 0x25}, {packet_rates_line, 61, 0x00}, {packet_rates_line, 0, 0x70},
    {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},
    {packet_rates_line, 4, 0x20},  {packet_rates_line, 5, 0x20},  {packet_rates_line, 6, 0x30},
    {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x20},
    {packet_rates_line, 10, 0x20}, {packet_rates_line, 11, 0x20}, {packet_rates_line, 12, 0x34},
    {packet_rates_line, 13, 0x20}, {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52},
    {packet_rates_line, 16, 0x3d}, {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x20},
    {packet_rates_line, 19, 0x20}, {packet_rates_line, 20, 0x30}, {packet_rates_line, 21, 0x2f},
    {packet_rates_line, 22, 0x35}, {packet_rates_line, 23, 0x33}, {packet_rates_line, 24, 0x36},
    {packet_rates_line, 25, 0x38}, {packet_rates_line, 26, 0x36}, {packet_rates_line, 27, 0x39},
    {packet_rates_line, 28, 0x39}, {packet_rates_line, 29, 0x35}, {packet_rates_line, 30, 0x20},
    {packet_rates_line, 31, 0x28}, {packet_rates_line, 32, 0x53}, {packet_rates_line, 33, 0x3d},
    {packet_rates_line, 34, 0x32}, {packet_rates_line, 35, 0x39}, {packet_rates_line, 36, 0x31},
    {packet_rates_line, 37, 0x2f}, {packet_rates_line, 38, 0x20}, {packet_rates_line, 39, 0x20},
    {packet_rates_line, 40, 0x32}, {packet_rates_line, 41, 0x36}, {packet_rates_line, 42, 0x38},
    {packet_rates_line, 43, 0x2c}, {packet_rates_line, 44, 0x20}, {packet_rates_line, 45, 0x52},
    {packet_rates_line, 46, 0x3d}, {packet_rates_line, 47, 0x32}, {packet_rates_line, 48, 0x35},
    {packet_rates_line, 49, 0x31}, {packet_rates_line, 50, 0x2f}, {packet_rates_line, 51, 0x20},
    {packet_rates_line, 52, 0x20}, {packet_rates_line, 53, 0x32}, {packet_rates_line, 54, 0x33},
    {packet_rates_line, 55, 0x30}, {packet_rates_line, 56, 0x29}, {packet_rates_line, 57, 0x20},
    {packet_rates_line, 58, 0x43}, {packet_rates_line, 59, 0x3d}, {packet_rates_line, 60, 0x20},
    {packet_rates_line, 61, 0x20}, {packet_rates_line, 62, 0x30}, {packet_rates_line, 63, 0x25},
    {packet_rates_line, 64, 0x00}, {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},
    {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x20},
    {packet_rates_line, 5, 0x20},  {packet_rates_line, 6, 0x31},  {packet_rates_line, 7, 0x2f},
    {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x20},
    {packet_rates_line, 11, 0x36}, {packet_rates_line, 12, 0x30}, {packet_rates_line, 13, 0x20},
    {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d},
    {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x20}, {packet_rates_line, 19, 0x20},
    {packet_rates_line, 20, 0x31}, {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20},
    {packet_rates_line, 23, 0x20}, {packet_rates_line, 24, 0x33}, {packet_rates_line, 25, 0x31},
    {packet_rates_line, 26, 0x34}, {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28},
    {packet_rates_line, 29, 0x53}, {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x32},
    {packet_rates_line, 32, 0x35}, {packet_rates_line, 33, 0x38}, {packet_rates_line, 34, 0x2f},
    {packet_rates_line, 35, 0x20}, {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x32},
    {packet_rates_line, 38, 0x33}, {packet_rates_line, 39, 0x39}, {packet_rates_line, 40, 0x2c},
    {packet_rates_line, 41, 0x20}, {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d},
    {packet_rates_line, 44, 0x32}, {packet_rates_line, 45, 0x32}, {packet_rates_line, 46, 0x33},
    {packet_rates_line, 47, 0x2f}, {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20},
    {packet_rates_line, 50, 0x32}, {packet_rates_line, 51, 0x30}, {packet_rates_line, 52, 0x35},
    {packet_rates_line, 53, 0x29}, {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43},
    {packet_rates_line, 56, 0x3d}, {packet_rates_line, 57, 0x31}, {packet_rates_line, 58, 0x36},
    {packet_rates_line, 59, 0x33}, {packet_rates_line, 60, 0x38}, {packet_rates_line, 61, 0x38},
    {packet_rates_line, 62, 0x30}, {packet_rates_line, 63, 0x37}, {packet_rates_line, 64, 0x25},
    {packet_rates_line, 65, 0x00}, {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},
    {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x38},
    {packet_rates_line, 5, 0x32},  {packet_rates_line, 6, 0x34},  {packet_rates_line, 7, 0x2f},
    {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x20},
    {packet_rates_line, 11, 0x20}, {packet_rates_line, 12, 0x36}, {packet_rates_line, 13, 0x20},
    {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d},
    {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x38}, {packet_rates_line, 19, 0x32},
    {packet_rates_line, 20, 0x34}, {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20},
    {packet_rates_line, 23, 0x20}, {packet_rates_line, 24, 0x39}, {packet_rates_line, 25, 0x34},
    {packet_rates_line, 26, 0x32}, {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28},
    {packet_rates_line, 29, 0x53}, {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x37},
    {packet_rates_line, 32, 0x37}, {packet_rates_line, 33, 0x36}, {packet_rates_line, 34, 0x2f},
    {packet_rates_line, 35, 0x20}, {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x37},
    {packet_rates_line, 38, 0x31}, {packet_rates_line, 39, 0x37}, {packet_rates_line, 40, 0x2c},
    {packet_rates_line, 41, 0x20}, {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d},
    {packet_rates_line, 44, 0x36}, {packet_rates_line, 45, 0x37}, {packet_rates_line, 46, 0x30},
    {packet_rates_line, 47, 0x2f}, {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20},
    {packet_rates_line, 50, 0x36}, {packet_rates_line, 51, 0x31}, {packet_rates_line, 52, 0x35},
    {packet_rates_line, 53, 0x29}, {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43},
    {packet_rates_line, 56, 0x3d}, {packet_rates_line, 57, 0x2d}, {packet_rates_line, 58, 0x33},
    {packet_rates_line, 59, 0x36}, {packet_rates_line, 60, 0x36}, {packet_rates_line, 61, 0x25},
    {packet_rates_line, 62, 0x00}, {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},
    {packet_rates_line, 2, 0x3d},  {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x20},
    {packet_rates_line, 5, 0x20},  {packet_rates_line, 6, 0x31},  {packet_rates_line, 7, 0x2f},
    {packet_rates_line, 8, 0x20},  {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x20},
    {packet_rates_line, 11, 0x20}, {packet_rates_line, 12, 0x30}, {packet_rates_line, 13, 0x20},
    {packet_rates_line, 14, 0x70}, {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d},
    {packet_rates_line, 17, 0x20}, {packet_rates_line, 18, 0x20}, {packet_rates_line, 19, 0x20},
    {packet_rates_line, 20, 0x31}, {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20},
    {packet_rates_line, 23, 0x20}, {packet_rates_line, 24, 0x39}, {packet_rates_line, 25, 0x34},
    {packet_rates_line, 26, 0x32}, {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28},
    {packet_rates_line, 29, 0x53}, {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x37},
    {packet_rates_line, 32, 0x37}, {packet_rates_line, 33, 0x36}, {packet_rates_line, 34, 0x2f},
    {packet_rates_line, 35, 0x20}, {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x37},
    {packet_rates_line, 38, 0x31}, {packet_rates_line, 39, 0x37}, {packet_rates_line, 40, 0x2c},
    {packet_rates_line, 41, 0x20}, {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d},
    {packet_rates_line, 44, 0x36}, {packet_rates_line, 45, 0x37}, {packet_rates_line, 46, 0x30},
    {packet_rates_line, 47, 0x2f}, {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20},
    {packet_rates_line, 50, 0x36}, {packet_rates_line, 51, 0x31}, {packet_rates_line, 52, 0x35},
    {packet_rates_line, 53, 0x29}, {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43},
    {packet_rates_line, 56, 0x3d}, {packet_rates_line, 57, 0x20}, {packet_rates_line, 58, 0x20},
    {packet_rates_line, 59, 0x30}, {packet_rates_line, 60, 0x25}, {packet_rates_line, 61, 0x00},
    {packet_rates_line, 0, 0x70},  {packet_rates_line, 1, 0x53},  {packet_rates_line, 2, 0x3d},
    {packet_rates_line, 3, 0x20},  {packet_rates_line, 4, 0x20},  {packet_rates_line, 5, 0x20},
    {packet_rates_line, 6, 0x30},  {packet_rates_line, 7, 0x2f},  {packet_rates_line, 8, 0x20},
    {packet_rates_line, 9, 0x20},  {packet_rates_line, 10, 0x20}, {packet_rates_line, 11, 0x20},
    {packet_rates_line, 12, 0x31}, {packet_rates_line, 13, 0x20}, {packet_rates_line, 14, 0x70},
    {packet_rates_line, 15, 0x52}, {packet_rates_line, 16, 0x3d}, {packet_rates_line, 17, 0x20},
    {packet_rates_line, 18, 0x20}, {packet_rates_line, 19, 0x20}, {packet_rates_line, 20, 0x30},
    {packet_rates_line, 21, 0x2f}, {packet_rates_line, 22, 0x20}, {packet_rates_line, 23, 0x20},
    {packet_rates_line, 24, 0x39}, {packet_rates_line, 25, 0x34}, {packet_rates_line, 26, 0x32},
    {packet_rates_line, 27, 0x20}, {packet_rates_line, 28, 0x28}, {packet_rates_line, 29, 0x53},
    {packet_rates_line, 30, 0x3d}, {packet_rates_line, 31, 0x37}, {packet_rates_line, 32, 0x37},
    {packet_rates_line, 33, 0x36}, {packet_rates_line, 34, 0x2f}, {packet_rates_line, 35, 0x20},
    {packet_rates_line, 36, 0x20}, {packet_rates_line, 37, 0x37}, {packet_rates_line, 38, 0x31},
    {packet_rates_line, 39, 0x37}, {packet_rates_line, 40, 0x2c}, {packet_rates_line, 41, 0x20},
    {packet_rates_line, 42, 0x52}, {packet_rates_line, 43, 0x3d}, {packet_rates_line, 44, 0x36},
    {packet_rates_line, 45, 0x37}, {packet_rates_line, 46, 0x30}, {packet_rates_line, 47, 0x2f},
    {packet_rates_line, 48, 0x20}, {packet_rates_line, 49, 0x20}, {packet_rates_line, 50, 0x36},
    {packet_rates_line, 51, 0x31}, {packet_rates_line, 52, 0x35}, {packet_rates_line, 53, 0x29},
    {packet_rates_line, 54, 0x20}, {packet_rates_line, 55, 0x43}, {packet_rates_line, 56, 0x3d},
    {packet_rates_line, 57, 0x2d}, {packet_rates_line, 58, 0x32}, {packet_rates_line, 59, 0x35},
    {packet_rates_line, 60, 0x33}, {packet_rates_line, 61, 0x30}, {packet_rates_line, 62, 0x30},
    {packet_rates_line, 63, 0x25}, {packet_rates_line, 64, 0x00},
};

enum PacketRatesCalled : uint8_t { packet_rates_calls_clock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PacketRatesCall {
    PacketRatesCalled called{};
    uint8_t argument_count{};
    PacketRatesRef arguments[1]{};
    PacketRatesRef result{};
};

inline constexpr PacketRatesCall packet_rates_calls[] = {
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
    {packet_rates_calls_clock, 0, {}, {-1, 100}},
};

// End of reference cases hvpmtvthgv.
/// Applies the changed bytes to a case's starting buffer, keeping untouched bytes intact.
template <class Input, class Changes>
void traffic_changes(
    const Input& input, const Changes& changes, int buffer, std::span<uint8_t> bytes
) {
    for (const auto& change : std::span(changes).subspan(input.first_change, input.change_count)) {
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = change.value;
    }
}

/// Checks both the result and the final word and bit, including reads ending at a boundary.
template <class Cases, class Changes, class Read>
void test_bit_fields(const Cases& cases, const Changes& changes, Read read) {
    for (const auto& c : cases) {
        oa::netgame::BitReader reader{
            c.data_bytes_in, sizeof c.data_bytes_in, c.reader_word, c.reader_bit
        };
        OA_CHECK(read(&reader, c.width) == c.result);
        std::array<uint8_t, 12> expected{};
        auto* next = expected.data();
        for (const auto value :
             {static_cast<uint32_t>(c.reader_storage.offset), c.reader_word, c.reader_bit}) {
            oa::base::bytes::store_le32(next, value);
            next += sizeof value;
        }
        traffic_changes(c, changes, c.self.buffer, expected);
        oa::base::bytes::ByteReader state(expected);
        OA_CHECK(reader.base == c.data_bytes_in + state.u32());
        OA_CHECK(reader.word_index == state.u32());
        OA_CHECK(reader.bit_position == state.u32());
        OA_CHECK(!oa::netgame::bit_reader_overrun(&reader));
    }
}

/// Checks the first cleared word, the inline capacity, and arbitrary byte replacement.
void test_bit_storage() {
    for (const auto& c : bit_start_cases) {
        std::array<uint8_t, 1040> storage{};
        storage.fill(0x5a);
        auto expected = storage;
        // The storage reference is relative to the start of this writer.
        constexpr std::size_t cursor_words = 3;
        oa::base::bytes::store_le32(
            expected.data() + cursor_words * sizeof(uint32_t),
            static_cast<uint32_t>(c.writer_storage.offset)
        );
        traffic_changes(c, bit_start_changes, c.self.buffer, expected);
        oa::base::bytes::ByteReader state(expected);
        oa::netgame::BitWriter writer{};
        writer.word_index = 91;
        writer.bit_position = 17;
        writer.storage = storage.data();
        constexpr std::size_t header_bytes = 16;
        oa::netgame::bit_writer_init(
            &writer, storage.data() + header_bytes, oa::netgame::unit_state_writer_words
        );
        OA_CHECK(writer.word_index == state.u32());
        OA_CHECK(writer.bit_position == state.u32());
        OA_CHECK(writer.capacity_words == state.u32());
        OA_CHECK(writer.storage == storage.data() + state.u32());
        OA_CHECK(writer.error == oa::netgame::WireError::ok);
        OA_CHECK(
            std::equal(
                storage.begin() + header_bytes, storage.end(), expected.begin() + header_bytes
            )
        );
    }
    for (const auto& c : bit_patch_cases) {
        std::array<uint8_t, 1024> data{};
        data.fill(0x5a);
        auto expected = data;
        traffic_changes(c, bit_patch_changes, c.writer_storage.buffer, expected);
        oa::netgame::BitWriter writer{};
        oa::netgame::bit_writer_attach(
            &writer, data.data(), oa::netgame::unit_state_writer_words, 0, 0
        );
        oa::netgame::bit_writer_patch_byte(&writer, c.at, c.value);
        OA_CHECK(data == expected);
        OA_CHECK(writer.error == oa::netgame::WireError::ok);
        OA_CHECK(writer.storage == data.data());
        OA_CHECK(writer.word_index == 0);
        OA_CHECK(writer.bit_position == 0);
    }
    test_bit_fields(bit_unsigned_cases, bit_unsigned_changes, oa::netgame::bit_reader_read);
    test_bit_fields(bit_signed_cases, bit_signed_changes, oa::netgame::bit_reader_read_signed);
}

/// Sets up traffic by type at both ends of the allowed range and on either side.
template <class Input>
void fill_record_counters(oa::netgame::TrafficStats& stats, const Input& c) {
    stats.record_count[0][0] = c.in_reserved_records;
    stats.record_bytes[0][0] = c.in_reserved_bytes;
    stats.record_count[0][1] = c.out_reserved_records;
    stats.record_bytes[0][1] = c.out_reserved_bytes;
    stats.record_count[1][0] = c.in_unused_records;
    stats.record_bytes[1][0] = c.in_unused_bytes;
    stats.record_count[1][1] = c.out_unused_records;
    stats.record_bytes[1][1] = c.out_unused_bytes;
    stats.record_count[2][0] = c.in_first_records;
    stats.record_bytes[2][0] = c.in_first_bytes;
    stats.record_count[2][1] = c.out_first_records;
    stats.record_bytes[2][1] = c.out_first_bytes;
    stats.record_count[19][0] = c.in_conversion_records;
    stats.record_bytes[19][0] = c.in_conversion_bytes;
    stats.record_count[19][1] = c.out_conversion_records;
    stats.record_bytes[19][1] = c.out_conversion_bytes;
    stats.record_count[45][0] = c.in_names_records;
    stats.record_bytes[45][0] = c.in_names_bytes;
    stats.record_count[45][1] = c.out_names_records;
    stats.record_bytes[45][1] = c.out_names_bytes;
    stats.record_count[46][0] = c.in_transfer_records;
    stats.record_bytes[46][0] = c.in_transfer_bytes;
    stats.record_count[46][1] = c.out_transfer_records;
    stats.record_bytes[46][1] = c.out_transfer_bytes;
}

/// Checks the recorded traffic table slots, including all four columns.
template <class Input>
void check_record_counters(const oa::netgame::TrafficStats& stats, const Input& c) {
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[0][0]) ==
        (c.in_reserved_records_written ? c.in_reserved_records_after : c.in_reserved_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[0][0]) ==
        (c.in_reserved_bytes_written ? c.in_reserved_bytes_after : c.in_reserved_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[0][1]) ==
        (c.out_reserved_records_written ? c.out_reserved_records_after : c.out_reserved_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[0][1]) ==
        (c.out_reserved_bytes_written ? c.out_reserved_bytes_after : c.out_reserved_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[1][0]) ==
        (c.in_unused_records_written ? c.in_unused_records_after : c.in_unused_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[1][0]) ==
        (c.in_unused_bytes_written ? c.in_unused_bytes_after : c.in_unused_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[1][1]) ==
        (c.out_unused_records_written ? c.out_unused_records_after : c.out_unused_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[1][1]) ==
        (c.out_unused_bytes_written ? c.out_unused_bytes_after : c.out_unused_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[2][0]) ==
        (c.in_first_records_written ? c.in_first_records_after : c.in_first_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[2][0]) ==
        (c.in_first_bytes_written ? c.in_first_bytes_after : c.in_first_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[2][1]) ==
        (c.out_first_records_written ? c.out_first_records_after : c.out_first_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[2][1]) ==
        (c.out_first_bytes_written ? c.out_first_bytes_after : c.out_first_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[19][0]) ==
        (c.in_conversion_records_written ? c.in_conversion_records_after : c.in_conversion_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[19][0]) ==
        (c.in_conversion_bytes_written ? c.in_conversion_bytes_after : c.in_conversion_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[19][1]) == (c.out_conversion_records_written
                                                                 ? c.out_conversion_records_after
                                                                 : c.out_conversion_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[19][1]) ==
        (c.out_conversion_bytes_written ? c.out_conversion_bytes_after : c.out_conversion_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[45][0]) ==
        (c.in_names_records_written ? c.in_names_records_after : c.in_names_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[45][0]) ==
        (c.in_names_bytes_written ? c.in_names_bytes_after : c.in_names_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[45][1]) ==
        (c.out_names_records_written ? c.out_names_records_after : c.out_names_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[45][1]) ==
        (c.out_names_bytes_written ? c.out_names_bytes_after : c.out_names_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[46][0]) ==
        (c.in_transfer_records_written ? c.in_transfer_records_after : c.in_transfer_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[46][0]) ==
        (c.in_transfer_bytes_written ? c.in_transfer_bytes_after : c.in_transfer_bytes)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_count[46][1]) ==
        (c.out_transfer_records_written ? c.out_transfer_records_after : c.out_transfer_records)
    );
    OA_CHECK(
        static_cast<uint32_t>(stats.record_bytes[46][1]) ==
        (c.out_transfer_bytes_written ? c.out_transfer_bytes_after : c.out_transfer_bytes)
    );
}

/// Checks whole-channel totals even for record types outside the table.
void test_record_counters() {
    for (const auto& c : traffic_reset_cases) {
        oa::netgame::TrafficStats stats{};
        fill_record_counters(stats, c);
        stats.reset_tick = c.stamp;
        stats.condensed_bytes = c.compressed;
        stats.received_datagrams = c.received_datagrams;
        stats.received_bytes = c.received_bytes;
        stats.sent_datagrams = c.sent_datagrams;
        stats.sent_bytes = c.sent_bytes;
        stats.channel_records[0] = c.received_records;
        stats.channel_records[1] = c.sent_records;
        stats.channel_bytes[0] = c.inbound;
        stats.channel_bytes[1] = c.outbound;
        oa::netgame::traffic_stats_reset(&stats, c.game_tick);
        OA_CHECK(
            static_cast<uint32_t>(stats.reset_tick) == (c.stamp_written ? c.stamp_after : c.stamp)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.condensed_bytes) ==
            (c.compressed_written ? c.compressed_after : c.compressed)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.received_datagrams) ==
            (c.received_datagrams_written ? c.received_datagrams_after : c.received_datagrams)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.received_bytes) ==
            (c.received_bytes_written ? c.received_bytes_after : c.received_bytes)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.sent_datagrams) ==
            (c.sent_datagrams_written ? c.sent_datagrams_after : c.sent_datagrams)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.sent_bytes) ==
            (c.sent_bytes_written ? c.sent_bytes_after : c.sent_bytes)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_records[0]) ==
            (c.received_records_written ? c.received_records_after : c.received_records)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_records[1]) ==
            (c.sent_records_written ? c.sent_records_after : c.sent_records)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_bytes[0]) ==
            (c.inbound_written ? c.inbound_after : c.inbound)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_bytes[1]) ==
            (c.outbound_written ? c.outbound_after : c.outbound)
        );
        check_record_counters(stats, c);
    }
    for (const auto& c : traffic_record_cases) {
        oa::netgame::TrafficStats stats{};
        fill_record_counters(stats, c);
        stats.channel_records[0] = c.received_records;
        stats.channel_records[1] = c.sent_records;
        stats.channel_bytes[0] = c.inbound;
        stats.channel_bytes[1] = c.outbound;
        oa::netgame::traffic_stats_count_record(
            &stats,
            c.tag,
            c.size,
            static_cast<oa::netgame::TrafficChannel>(c.direction),
            kingdoms_record_layout().last_type
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_records[0]) ==
            (c.received_records_written ? c.received_records_after : c.received_records)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_records[1]) ==
            (c.sent_records_written ? c.sent_records_after : c.sent_records)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_bytes[0]) ==
            (c.inbound_written ? c.inbound_after : c.inbound)
        );
        OA_CHECK(
            static_cast<uint32_t>(stats.channel_bytes[1]) ==
            (c.outbound_written ? c.outbound_after : c.outbound)
        );
        check_record_counters(stats, c);
    }
    for (const auto& c : traffic_sum_cases) {
        oa::netgame::TrafficStats stats{};
        fill_record_counters(stats, c);
        net_sum_record_traffic(stats);
        check_record_counters(stats, c);
    }
}

/// Checks sample timing, packet-rate rounding, wraparound, and the displayed bytes.
void test_packet_line() {
    for (const auto& c : packet_rates_cases) {
        oa::netgame::TrafficStats stats{};
        PacketRateCounts counts{};
        auto& d = stats.debug;
        stats.received_datagrams = c.received_datagrams;
        stats.received_bytes = c.received_bytes;
        stats.sent_datagrams = c.sent_datagrams;
        stats.sent_bytes = c.sent_bytes;
        stats.channel_records[0] = c.received_records;
        stats.channel_records[1] = c.sent_records;
        stats.channel_bytes[0] = c.inbound;
        stats.channel_bytes[1] = c.outbound;
        stats.condensed_bytes = c.compressed;
        d.sample_time = c.sample_time;
        d.sampled_received_datagrams = c.sampled_received_datagrams;
        d.received_datagram_rate = c.received_datagram_rate;
        d.sampled_sent_datagrams = c.sampled_sent_datagrams;
        d.sent_datagram_rate = c.sent_datagram_rate;
        d.sampled_received_bytes = c.sampled_received_bytes;
        d.received_rate = c.received_rate;
        d.sampled_sent_bytes = c.sampled_sent_bytes;
        d.sent_rate = c.sent_rate;
        d.sampled_condensed_bytes = c.sampled_condensed_bytes;
        d.sampled_record_bytes[0] = c.sampled_inbound;
        d.sampled_record_bytes[1] = c.sampled_outbound;
        d.record_rate[0] = c.in_rate;
        d.record_rate[1] = c.out_rate;
        counts.sampled_received = c.sampled_in_count;
        counts.sampled_sent = c.sampled_out_count;
        counts.received_rate = c.in_count_rate;
        counts.sent_rate = c.out_count_rate;
        d.condensed_percent = static_cast<int32_t>(c.condensed_percent);
        const auto& call = packet_rates_calls[c.first_call];
        OA_CHECK(call.called == packet_rates_calls_clock);
        OA_CHECK(call.argument_count == 0);
        oa::kingdoms::media::video::DisplayTables display{};
        display.time_scale = static_cast<uint32_t>(call.result.offset);
        uint32_t samples = 0;
        oa::kingdoms::media::video::ClockHooks clock{};
        clock.context = &samples;
        clock.seconds = [](void* context) {
            ++*static_cast<uint32_t*>(context);
            return 1.0;
        };
        std::array<char, 140> line{};
        line.fill(static_cast<char>(0xee));
        std::array<uint8_t, 140> expected{};
        expected.fill(0xee);
        traffic_changes(c, packet_rates_changes, c.dest.buffer, expected);
        net_format_packet_rate_line(stats, counts, display, clock, line);
        OA_CHECK(samples == c.call_count);
        OA_CHECK(std::memcmp(line.data(), expected.data(), line.size()) == 0);
        OA_CHECK(
            static_cast<uint32_t>(d.sample_time) ==
            (c.sample_time_written ? c.sample_time_after : c.sample_time)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_received_datagrams) ==
            (c.sampled_received_datagrams_written ? c.sampled_received_datagrams_after
                                                  : c.sampled_received_datagrams)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.received_datagram_rate) == (c.received_datagram_rate_written
                                                                    ? c.received_datagram_rate_after
                                                                    : c.received_datagram_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_sent_datagrams) == (c.sampled_sent_datagrams_written
                                                                    ? c.sampled_sent_datagrams_after
                                                                    : c.sampled_sent_datagrams)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sent_datagram_rate) ==
            (c.sent_datagram_rate_written ? c.sent_datagram_rate_after : c.sent_datagram_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_received_bytes) == (c.sampled_received_bytes_written
                                                                    ? c.sampled_received_bytes_after
                                                                    : c.sampled_received_bytes)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.received_rate) ==
            (c.received_rate_written ? c.received_rate_after : c.received_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_sent_bytes) ==
            (c.sampled_sent_bytes_written ? c.sampled_sent_bytes_after : c.sampled_sent_bytes)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sent_rate) ==
            (c.sent_rate_written ? c.sent_rate_after : c.sent_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_condensed_bytes) ==
            (c.sampled_condensed_bytes_written ? c.sampled_condensed_bytes_after
                                               : c.sampled_condensed_bytes)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_record_bytes[0]) ==
            (c.sampled_inbound_written ? c.sampled_inbound_after : c.sampled_inbound)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.sampled_record_bytes[1]) ==
            (c.sampled_outbound_written ? c.sampled_outbound_after : c.sampled_outbound)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.record_rate[0]) ==
            (c.in_rate_written ? c.in_rate_after : c.in_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.record_rate[1]) ==
            (c.out_rate_written ? c.out_rate_after : c.out_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(counts.sampled_received) ==
            (c.sampled_in_count_written ? c.sampled_in_count_after : c.sampled_in_count)
        );
        OA_CHECK(
            static_cast<uint32_t>(counts.sampled_sent) ==
            (c.sampled_out_count_written ? c.sampled_out_count_after : c.sampled_out_count)
        );
        OA_CHECK(
            static_cast<uint32_t>(counts.received_rate) ==
            (c.in_count_rate_written ? c.in_count_rate_after : c.in_count_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(counts.sent_rate) ==
            (c.out_count_rate_written ? c.out_count_rate_after : c.out_count_rate)
        );
        OA_CHECK(
            static_cast<uint32_t>(d.condensed_percent) ==
            (c.condensed_percent_written ? c.condensed_percent_after : c.condensed_percent)
        );
    }
}

/// Checks bit streams, per-type traffic, and the network statistics line.
void test_traffic() {
    test_bit_storage();
    test_record_counters();
    test_packet_line();
}

// Reference cases, generated: set sxmgkwzqsm, 13 cases. Do not edit by hand.
enum SeatToggleBuffer : int8_t { seat_toggle_game, seat_toggle_console, seat_toggle_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatToggleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeatToggleCase {
    SeatToggleRef command{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    SeatToggleRef game_setup{};
    uint8_t game_local{};
    uint32_t game_sentinel_busy{};
    uint8_t game_sentinel_status{};
    uint8_t game_sentinel_index{};
    int32_t console_count{};
    uint8_t setup_role{};
    SeatToggleRef root{};
    /// Index into seat_toggle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_toggle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SeatToggleCase seat_toggle_cases[] = {
    {{seat_toggle_console, 0},
     1u,
     1u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     0,
     2,
     0,
     1},
    {{seat_toggle_console, 0},
     1u,
     2u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     2,
     2,
     1,
     1},
    {{seat_toggle_console, 0},
     1u,
     3u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     4,
     2,
     2,
     1},
    {{seat_toggle_console, 0},
     1u,
     4u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     6,
     0,
     3,
     1},
    {{seat_toggle_console, 0},
     1u,
     0u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     6,
     0,
     4,
     1},
    {{seat_toggle_console, 0},
     1u,
     2u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     6,
     2,
     5,
     1},
    {{seat_toggle_console, 0},
     1u,
     1u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     8,
     0,
     6,
     1},
    {{seat_toggle_console, 0},
     1u,
     1u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     8,
     0,
     7,
     1},
    {{seat_toggle_console, 0},
     0u,
     1u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     8,
     0,
     8,
     1},
    {{seat_toggle_console, 0},
     1u,
     1u,
     10u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     8,
     0,
     9,
     1},
    {{seat_toggle_console, 0},
     256u,
     1u,
     11u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     2,
     4u,
     {seat_toggle_game, 0},
     8,
     2,
     10,
     1},
    {{seat_toggle_console, 0},
     1u,
     1u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     0u,
     0u,
     0u,
     1,
     4u,
     {seat_toggle_game, 0},
     10,
     0,
     11,
     1},
    {{seat_toggle_console, 0},
     1u,
     1u,
     9u,
     {seat_toggle_setup, 0},
     5u,
     1u,
     2u,
     7u,
     2,
     4u,
     {seat_toggle_game, 0},
     10,
     0,
     12,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatToggleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeatToggleChange seat_toggle_changes[] = {
    {seat_toggle_game, 11902, 0x02},
    {seat_toggle_setup, 132, 0x02},
    {seat_toggle_game, 11902, 0x01},
    {seat_toggle_setup, 132, 0x01},
    {seat_toggle_game, 11902, 0x01},
    {seat_toggle_setup, 132, 0x01},
    {seat_toggle_game, 11902, 0x01},
    {seat_toggle_setup, 132, 0x01},
    {seat_toggle_game, 11902, 0x02},
    {seat_toggle_setup, 132, 0x02},
};

enum SeatToggleCalled : uint8_t { seat_toggle_calls_token };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatToggleCall {
    SeatToggleCalled called{};
    uint8_t argument_count{};
    SeatToggleRef arguments[3]{};
    SeatToggleRef result{};
};

inline constexpr SeatToggleCall seat_toggle_calls[] = {
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 265}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 10}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 4294967295}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 9}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 5}},
    {seat_toggle_calls_token, 3, {{seat_toggle_console, 0}, {-1, 1}, {-1, 5}}, {-1, 10}},
};

// End of reference cases sxmgkwzqsm.
// Reference cases, generated: set tshgrwjpny, 12 cases. Do not edit by hand.
enum SlotLogoBuffer : int8_t {
    slot_logo_game,
    slot_logo_console,
    slot_logo_setup,
    slot_logo_cache
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotLogoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SlotLogoCase {
    SlotLogoRef command{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    SlotLogoRef game_setup{};
    SlotLogoRef game_cache{};
    int32_t console_count{};
    uint8_t setup_colour{};
    uint32_t cache_held{};
    SlotLogoRef root{};
    /// Index into slot_logo_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slot_logo_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SlotLogoCase slot_logo_cases[] = {
    {{slot_logo_console, 0},
     1u,
     1u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     0,
     2,
     0,
     5},
    {{slot_logo_console, 0},
     1u,
     2u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     2,
     2,
     5,
     5},
    {{slot_logo_console, 0},
     1u,
     3u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     4,
     2,
     10,
     5},
    {{slot_logo_console, 0},
     1u,
     0u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     15,
     4},
    {{slot_logo_console, 0},
     1u,
     4u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     19,
     4},
    {{slot_logo_console, 0},
     1u,
     1u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     23,
     3},
    {{slot_logo_console, 0},
     1u,
     1u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     26,
     2},
    {{slot_logo_console, 0},
     1u,
     1u,
     10u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     28,
     4},
    {{slot_logo_console, 0},
     0u,
     1u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     32,
     4},
    {{slot_logo_console, 0},
     1u,
     1u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     36,
     4},
    {{slot_logo_console, 0},
     1u,
     3u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     0,
     40,
     3},
    {{slot_logo_console, 0},
     2u,
     1u,
     9u,
     {slot_logo_setup, 0},
     {slot_logo_cache, 0},
     3,
     243u,
     47u,
     {slot_logo_game, 0},
     6,
     2,
     43,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SlotLogoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SlotLogoChange slot_logo_changes[] = {
    {slot_logo_setup, 134, 0x00},
    {slot_logo_cache, 12, 0x00},
    {slot_logo_setup, 134, 0x09},
    {slot_logo_cache, 12, 0x00},
    {slot_logo_setup, 134, 0x04},
    {slot_logo_cache, 12, 0x00},
    {slot_logo_setup, 134, 0x08},
    {slot_logo_cache, 12, 0x00},
};

enum SlotLogoCalled : uint8_t { slot_logo_calls_token, slot_logo_calls_chat };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SlotLogoCall {
    SlotLogoCalled called{};
    uint8_t argument_count{};
    SlotLogoRef arguments[4]{};
    SlotLogoRef result{};
};

inline constexpr SlotLogoCall slot_logo_calls[] = {
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 4}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 4}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 4}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 3}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 3}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 5}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 5}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 10}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 10}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 4294967295}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 2}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 2}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 7}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 7}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 10}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 256}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 256}},
    {slot_logo_calls_chat, 4, {{-3, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 8}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 8}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 1}, {-1, 0}}, {-1, 8}},
    {slot_logo_calls_token, 3, {{slot_logo_console, 0}, {-1, 2}, {-1, 0}}, {-1, 9}},
};

// End of reference cases tshgrwjpny.
// Reference cases, generated: set zmznwphyxk, 11 cases. Do not edit by hand.
enum SeatSelectionBuffer : int8_t { seat_selection_game, seat_selection_console };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatSelectionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeatSelectionCase {
    SeatSelectionRef command{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint8_t game_local{};
    uint8_t game_periodic{};
    int32_t console_count{};
    SeatSelectionRef root{};
    /// Index into seat_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SeatSelectionCase seat_selection_cases[] = {
    {{seat_selection_console, 0}, 1u, 1u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 0, 2, 0, 4},
    {{seat_selection_console, 0}, 1u, 2u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 2, 2, 4, 4},
    {{seat_selection_console, 0}, 1u, 3u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 8, 2},
    {{seat_selection_console, 0}, 1u, 4u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 10, 1},
    {{seat_selection_console, 0}, 1u, 0u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 11, 1},
    {{seat_selection_console, 0}, 1u, 1u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 12, 1},
    {{seat_selection_console, 0}, 1u, 1u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 13, 1},
    {{seat_selection_console, 0}, 0u, 1u, 9u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 14, 1},
    {{seat_selection_console, 0}, 1u, 1u, 10u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 0, 15, 1},
    {{seat_selection_console, 0}, 256u, 1u, 11u, 5u, 8u, 2, {seat_selection_game, 0}, 4, 2, 16, 4},
    {{seat_selection_console, 0}, 1u, 1u, 9u, 5u, 8u, 1, {seat_selection_game, 0}, 6, 0, 20, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatSelectionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeatSelectionChange seat_selection_changes[] = {
    {seat_selection_game, 12398, 0x09},
    {seat_selection_game, 12399, 0x09},
    {seat_selection_game, 12398, 0x09},
    {seat_selection_game, 12399, 0x09},
    {seat_selection_game, 12398, 0x09},
    {seat_selection_game, 12399, 0x09},
};

enum SeatSelectionCalled : uint8_t { seat_selection_calls_token };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatSelectionCall {
    SeatSelectionCalled called{};
    uint8_t argument_count{};
    SeatSelectionRef arguments[3]{};
    SeatSelectionRef result{};
};

inline constexpr SeatSelectionCall seat_selection_calls[] = {
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 10}},
    {seat_selection_calls_token,
     3,
     {{seat_selection_console, 0}, {-1, 1}, {-1, 0}},
     {-1, 4294967295}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 9}},
    {seat_selection_calls_token, 3, {{seat_selection_console, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
};

// End of reference cases zmznwphyxk.
// Reference cases, generated: set jrrtkpsrjw, 4 cases. Do not edit by hand.
enum PauseToggleBuffer : int8_t { pause_toggle_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseToggleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseToggleCase {
    uint32_t unused{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint32_t game_id{};
    uint16_t game_pause{};
    PauseToggleRef root{};
    /// Index into pause_toggle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pause_toggle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PauseToggleCase pause_toggle_cases[] = {
    {0u, 1u, 1u, 2882400001u, 42404u, {pause_toggle_game, 0}, 0, 1, 0, 1},
    {0u, 1u, 2u, 4276949556u, 30293u, {pause_toggle_game, 0}, 1, 1, 1, 1},
    {0u, 1u, 1u, 2147483649u, 1u, {pause_toggle_game, 0}, 2, 1, 2, 1},
    {0u, 1u, 2u, 536875009u, 0u, {pause_toggle_game, 0}, 3, 1, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PauseToggleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PauseToggleChange pause_toggle_changes[] = {
    {pause_toggle_game, 106314, 0xa5},
    {pause_toggle_game, 106314, 0x54},
    {pause_toggle_game, 106314, 0x00},
    {pause_toggle_game, 106314, 0x01},
};

enum PauseToggleCalled : uint8_t { pause_toggle_calls_send };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PauseToggleCall {
    PauseToggleCalled called{};
    uint8_t argument_count{};
    PauseToggleRef arguments[3]{};
    PauseToggleRef result{};
};

inline constexpr PauseToggleCall pause_toggle_calls[] = {
    {pause_toggle_calls_send, 3, {{-1, 2882400001}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {pause_toggle_calls_send, 3, {{-1, 4276949556}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {pause_toggle_calls_send, 3, {{-1, 2147483649}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {pause_toggle_calls_send, 3, {{-1, 536875009}, {-2, 0}, {-1, 3}}, {-1, 1}},
};

// End of reference cases jrrtkpsrjw.
// Reference cases, generated: set zzqmmwkshj, 11 cases. Do not edit by hand.
enum RejectChoiceBuffer : int8_t { reject_choice_game, reject_choice_packet };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RejectChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RejectChoiceCase {
    int32_t choice{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint32_t game_id{};
    RejectChoiceRef game_packet{};
    RejectChoiceRef root{};
    uint8_t enabled{};
    int32_t selected{};
    /// Index into reject_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reject_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RejectChoiceCase reject_choice_cases[] = {
    {4,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     0,
     7,
     0,
     3},
    {4,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     2u,
     265,
     7,
     7,
     3,
     3},
    {4,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     0u,
     9,
     14,
     0,
     6,
     0},
    {4,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     10,
     14,
     0,
     6,
     1},
    {8,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     14,
     0,
     7,
     1},
    {8,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     0u,
     9,
     14,
     0,
     8,
     0},
    {5,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     14,
     0,
     8,
     0},
    {3,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     14,
     0,
     8,
     0},
    {7,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     14,
     0,
     8,
     0},
    {9,
     1u,
     2u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     14,
     0,
     8,
     0},
    {4,
     1u,
     1u,
     9u,
     4207817814u,
     {reject_choice_packet, 0},
     {reject_choice_game, 0},
     1u,
     9,
     14,
     7,
     8,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RejectChoiceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RejectChoiceChange reject_choice_changes[] = {
    {reject_choice_game, 11745, 0x09}, {reject_choice_packet, 0, 0x19},
    {reject_choice_packet, 1, 0x56},   {reject_choice_packet, 2, 0x34},
    {reject_choice_packet, 3, 0xce},   {reject_choice_packet, 4, 0xfa},
    {reject_choice_packet, 5, 0x09},   {reject_choice_game, 11745, 0x09},
    {reject_choice_packet, 0, 0x19},   {reject_choice_packet, 1, 0x56},
    {reject_choice_packet, 2, 0x34},   {reject_choice_packet, 3, 0xce},
    {reject_choice_packet, 4, 0xfa},   {reject_choice_packet, 5, 0x09},
    {reject_choice_game, 11745, 0x09}, {reject_choice_packet, 0, 0x19},
    {reject_choice_packet, 1, 0x56},   {reject_choice_packet, 2, 0x34},
    {reject_choice_packet, 3, 0xce},   {reject_choice_packet, 4, 0xfa},
    {reject_choice_packet, 5, 0x09},
};

enum RejectChoiceCalled : uint8_t {
    reject_choice_calls_broadcast,
    reject_choice_calls_drop,
    reject_choice_calls_next
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RejectChoiceCall {
    RejectChoiceCalled called{};
    uint8_t argument_count{};
    RejectChoiceRef arguments[3]{};
    RejectChoiceRef result{};
};

inline constexpr RejectChoiceCall reject_choice_calls[] = {
    {reject_choice_calls_broadcast,
     3,
     {{-1, 4207817814}, {reject_choice_packet, 0}, {-1, 6}},
     {-1, 1}},
    {reject_choice_calls_drop, 1, {{-1, 4207817814}}, {-1, 0}},
    {reject_choice_calls_next, 0, {}, {-1, 0}},
    {reject_choice_calls_broadcast,
     3,
     {{-1, 4207817814}, {reject_choice_packet, 0}, {-1, 6}},
     {-1, 1}},
    {reject_choice_calls_drop, 1, {{-1, 4207817814}}, {-1, 0}},
    {reject_choice_calls_next, 0, {}, {-1, 0}},
    {reject_choice_calls_next, 0, {}, {-1, 0}},
    {reject_choice_calls_next, 0, {}, {-1, 0}},
    {reject_choice_calls_broadcast,
     3,
     {{-1, 4207817814}, {reject_choice_packet, 0}, {-1, 6}},
     {-1, 1}},
    {reject_choice_calls_drop, 1, {{-1, 4207817814}}, {-1, 0}},
    {reject_choice_calls_next, 0, {}, {-1, 0}},
};
// End of reference cases zzqmmwkshj.

namespace seat_checks {
using namespace oa::kingdoms;
namespace commands = oa::kingdoms::sim::core::commands;

struct Match {
    KingdomsGame game{};
    KingdomsNetSession network{};
    oa::kingdoms::sim::core::units::UnitEnv world{};
    std::array<KingdomsPlayerInfo, 11> info{};
    std::array<uint8_t, 6> packet{};
    Session session{game, network, world, info, packet};

    /// Populate the last playable seat, keeping its index independent of its position.
    template <class Case>
    void prepare(const Case& row) {
        auto& player = game.players[9];
        player.occupied = row.game_occupied;
        player.status = row.game_status;
        player.index = row.game_index;
    }
};

/// Apply the changed bytes to a copy, leaving every other byte pinned too.
template <class Record, class Case, class Change>
void check_record(
    const Record& before, const Record& after, const Case& row, const Change* changes, int buffer
) {
    const auto* first = reinterpret_cast<const uint8_t*>(&before);
    std::vector<uint8_t> expected(first, first + sizeof before);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer == buffer)
            expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, sizeof after) == 0);
}

/// Supply the recorded token values and check every argument as the command runs.
template <class Call>
struct Console {
    commands::ConsoleCommand command{};
    std::span<const Call> remaining{};
    int token{};
    int buffer{};

    commands::ConsoleHooks hooks() {
        return {
            this,
            [](
                void* context, const commands::ConsoleCommand& line, int32_t index, int32_t fallback
            ) noexcept -> int32_t {
                auto& self = *static_cast<Console*>(context);
                OA_CHECK(&line == &self.command);
                OA_CHECK(!self.remaining.empty());
                if (self.remaining.empty())
                    return fallback;
                const auto& call = self.remaining.front();
                self.remaining = self.remaining.subspan(1);
                OA_CHECK(call.called == self.token && call.argument_count == 3);
                OA_CHECK(call.arguments[0].buffer == self.buffer && call.arguments[0].offset == 0);
                OA_CHECK(call.arguments[1].offset == index);
                OA_CHECK(call.arguments[2].offset == fallback);
                const auto value = static_cast<int32_t>(call.result.offset);
                if (line.count <= index)
                    OA_CHECK(value == fallback);
                return value;
            }
        };
    }
};

/// Test all three playing roles, the spare index and inactive seats.
void toggle() {
    for (const auto& row : seat_toggle_cases) {
        Match m;
        m.prepare(row);
        m.game.local_seat = row.game_local;
        m.game.players[10].occupied = row.game_sentinel_busy;
        m.game.players[10].status = row.game_sentinel_status;
        m.game.players[10].index = row.game_sentinel_index;
        m.game.players[9].player_info = 10;
        KingdomsNetPlayerSetup setup{};
        setup.role = row.setup_role;
        m.info[9] = std::bit_cast<KingdomsPlayerInfo>(setup);
        const auto game = m.game;
        const auto info = m.info;
        Console<SeatToggleCall> console{
            {row.console_count},
            std::span(seat_toggle_calls).subspan(row.first_call, row.call_count),
            seat_toggle_calls_token,
            row.command.buffer
        };
        m.session.hooks.context = &m;
        m.session.hooks.set_status = [](void* context, KingdomsPlayer& player, uint8_t status) {
            auto& match = *static_cast<Match*>(context);
            OA_CHECK(&player == &match.game.players[9]);
            player.status = status;
            if (status != 3) {
                auto& target = match.info.at(player.player_info - 1);
                auto data = std::bit_cast<KingdomsNetPlayerSetup>(target);
                data.role = status;
                target = std::bit_cast<KingdomsPlayerInfo>(data);
            }
        };
        net_toggle_seat_status(m.session, console.command, console.hooks());
        OA_CHECK(console.remaining.empty());
        check_record(game, m.game, row, seat_toggle_changes, seat_toggle_game);
        check_record(info[9], m.info[9], row, seat_toggle_changes, seat_toggle_setup);
        OA_CHECK(std::memcmp(info.data(), m.info.data(), 9 * sizeof(KingdomsPlayerInfo)) == 0);
    }
}

/// Test both limits of the logo range, the cache rebuild and the error line.
void logo() {
    for (const auto& row : slot_logo_cases) {
        Match m;
        m.prepare(row);
        m.game.players[9].player_info = 10;
        m.game.object_cache = 1;
        m.info[9].colour = row.setup_colour;
        const auto game = m.game;
        const auto info = m.info;
        oa::kingdoms::sim::core::cache::ObjectCache cache{};
        cache.held = row.cache_held;
        Console<SlotLogoCall> console{
            {row.console_count},
            std::span(slot_logo_calls).subspan(row.first_call, row.call_count),
            slot_logo_calls_token,
            row.command.buffer
        };
        m.session.hooks.context = &console;
        m.session.hooks.chat = [](void* context,
                                  std::string_view text,
                                  uint8_t channel,
                                  uint16_t flags,
                                  uint8_t seat) {
            auto& rest = static_cast<Console<SlotLogoCall>*>(context)->remaining;
            OA_CHECK(!rest.empty());
            if (rest.empty())
                return;
            const auto& call = rest.front();
            rest = rest.subspan(1);
            OA_CHECK(call.called == slot_logo_calls_chat && call.argument_count == 4);
            OA_CHECK(std::string(text) == "Invalid logo setting");
            OA_CHECK(call.arguments[1].offset == channel);
            OA_CHECK(call.arguments[2].offset == flags);
            OA_CHECK(call.arguments[3].offset == seat);
        };
        net_set_slot_logo(m.session, console.command, console.hooks(), cache);
        OA_CHECK(console.remaining.empty());
        check_record(game, m.game, row, slot_logo_changes, slot_logo_game);
        check_record(info[9], m.info[9], row, slot_logo_changes, slot_logo_setup);
        OA_CHECK(std::memcmp(info.data(), m.info.data(), 9 * sizeof(KingdomsPlayerInfo)) == 0);
        OA_CHECK(std::memcmp(&info[10], &m.info[10], sizeof(KingdomsPlayerInfo)) == 0);
        uint32_t held = row.cache_held;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = slot_logo_changes[row.first_change + i];
            if (change.buffer == slot_logo_cache) {
                OA_CHECK(change.offset == 12);
                held = change.value;
            }
        }
        OA_CHECK(cache.held == held);
    }
}

/// Test local and computer seats, including the remote seat refusal.
void select_seat() {
    for (const auto& row : seat_selection_cases) {
        Match m;
        m.prepare(row);
        m.game.local_seat = row.game_local;
        m.game.periodic_seat = row.game_periodic;
        const auto game = m.game;
        Console<SeatSelectionCall> console{
            {row.console_count},
            std::span(seat_selection_calls).subspan(row.first_call, row.call_count),
            seat_selection_calls_token,
            row.command.buffer
        };
        net_set_local_and_periodic_seat(m.game, console.command, console.hooks());
        OA_CHECK(console.remaining.empty());
        check_record(game, m.game, row, seat_selection_changes, seat_selection_game);
    }
}

/// Capture the packet while guaranteed delivery is in effect.
void pause() {
    constexpr uint8_t payload[][3] = {{0x18, 0, 1}, {0x18, 0, 0}, {0x18, 0, 0}, {0x18, 0, 1}};
    for (const auto& row : pause_toggle_cases) {
        KingdomsGame game{};
        game.players[9].occupied = row.game_occupied;
        game.players[9].status = row.game_status;
        game.players[9].directplay_id = row.game_id;
        game.send_enable = 1;
        game.pause_bit = row.game_pause;
        const auto before = game;
        RecordSession session{game};

        struct Capture {
            RecordSession& session;
            uint32_t sender{};
            std::vector<uint8_t> bytes{};
            int flushes{};
        } capture{session};

        session.queued = true;
        session.hooks.context = &capture;
        session.hooks.flush = [](void* context, uint32_t force) {
            OA_CHECK(force == 1);
            ++static_cast<Capture*>(context)->flushes;
        };
        session.hooks.enqueue = [](void* context, uint32_t id, std::span<const uint8_t> packet) {
            auto& c = *static_cast<Capture*>(context);
            OA_CHECK(c.session.delivery.guaranteed);
            OA_CHECK(c.bytes.empty());
            c.bytes.assign(packet.begin(), packet.end());
            c.sender = id;
            return 1u;
        };
        session.delivery.guaranteed = false;
        net_broadcast_pause_toggle(session);
        check_record(before, game, row, pause_toggle_changes, pause_toggle_game);
        OA_CHECK(!session.delivery.guaranteed && capture.flushes == 2);
        OA_CHECK(row.call_count == 1);
        const auto& send = pause_toggle_calls[row.first_call];
        OA_CHECK(send.called == pause_toggle_calls_send && send.argument_count == 3);
        OA_CHECK(send.arguments[0].offset == capture.sender);
        OA_CHECK(send.arguments[2].offset == static_cast<int64_t>(capture.bytes.size()));
        OA_CHECK(std::ranges::equal(capture.bytes, payload[row.first_call]));
    }
}

/// Check the broadcast, local removal and next prompt in order.
void reject() {
    for (const auto& row : reject_choice_cases) {
        Match m;
        m.prepare(row);
        m.game.players[9].directplay_id = row.game_id;
        m.game.packet_buffer = 1;
        const auto before = m.game;
        const auto packet = m.packet;

        struct Prompt {
            std::vector<RejectChoiceCalled> events{};
            uint32_t sender{};
            uint32_t dropped{};
            std::vector<uint8_t> sent{};
        } prompt;

        m.session.hooks.context = &prompt;
        m.session.hooks.broadcast =
            [](void* context, uint32_t id, std::span<const uint8_t> bytes, Delivery mode) {
                auto& p = *static_cast<Prompt*>(context);
                p.events.push_back(reject_choice_calls_broadcast);
                p.sender = id;
                p.sent.assign(bytes.begin(), bytes.end());
                OA_CHECK(mode == Delivery::normal);
                return 1u;
            };
        m.session.hooks.drop = [](void* context, uint32_t id) {
            auto& p = *static_cast<Prompt*>(context);
            p.events.push_back(reject_choice_calls_drop);
            p.dropped = id;
        };
        const RejectHooks hooks{
            &prompt, [](void* context) {
                static_cast<Prompt*>(context)->events.push_back(reject_choice_calls_next);
            }
        };
        net_confirm_reject_code_9(m.session, row.enabled, row.selected, row.choice, hooks);
        check_record(before, m.game, row, reject_choice_changes, reject_choice_game);
        check_record(packet, m.packet, row, reject_choice_changes, reject_choice_packet);
        OA_CHECK(prompt.events.size() == row.call_count);
        for (size_t i = 0; i < prompt.events.size() && i < row.call_count; ++i) {
            const auto& call = reject_choice_calls[row.first_call + i];
            OA_CHECK(prompt.events[i] == call.called);
            if (call.called == reject_choice_calls_broadcast) {
                OA_CHECK(call.arguments[0].offset == prompt.sender);
                OA_CHECK(call.arguments[2].offset == static_cast<int64_t>(prompt.sent.size()));
                OA_CHECK(std::ranges::equal(prompt.sent, m.packet));
            }
            if (call.called == reject_choice_calls_drop)
                OA_CHECK(call.arguments[0].offset == prompt.dropped);
        }
    }
}
} // namespace seat_checks

namespace speed_checks {
using namespace oa::kingdoms;

// Reference cases, generated: set vkkzwpgjxv, 12 cases. Do not edit by hand.
enum SendSpeedBuffer : int8_t {
    send_speed_speed,
    send_speed_game,
    send_speed_online,
    send_speed_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendSpeedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SendSpeedCase {
    const char* name{};
    SendSpeedRef object{};
    int32_t value{};
    uint32_t send{};
    int32_t speed_target{};
    int32_t speed_live{};
    int32_t game_match_phase{};
    uint8_t online_fixed{};
    SendSpeedRef game_pointer{};
    SendSpeedRef online_pointer{};
    uint32_t online_ready{};
    bool online_ready_written{};
    uint32_t online_ready_after{};
    /// Index into send_speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_speed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SendSpeedCase send_speed_cases[] = {
    {"raise one",
     {send_speed_speed, 0},
     11,
     1u,
     10,
     10,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     0,
     2,
     0,
     6},
    {"back to normal",
     {send_speed_speed, 0},
     10,
     1u,
     9,
     9,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     2,
     2,
     6,
     6},
    {"slower",
     {send_speed_speed, 0},
     7,
     1u,
     8,
     8,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     4,
     2,
     12,
     6},
    {"received",
     {send_speed_speed, 0},
     12,
     0u,
     10,
     10,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     6,
     2,
     18,
     3},
    {"not in play",
     {send_speed_speed, 0},
     12,
     1u,
     10,
     10,
     1,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     8,
     2,
     21,
     4},
    {"unchanged",
     {send_speed_speed, 0},
     10,
     1u,
     10,
     5,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     10,
     0,
     25,
     2},
    {"above fastest",
     {send_speed_speed, 0},
     25,
     1u,
     19,
     19,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     10,
     2,
     27,
     6},
    {"below slowest",
     {send_speed_speed, 0},
     -2,
     1u,
     3,
     3,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     12,
     2,
     33,
     6},
    {"network floor",
     {send_speed_speed, 0},
     0,
     1u,
     3,
     3,
     3,
     0u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     14,
     2,
     39,
     6},
    {"online fixed",
     {send_speed_speed, 0},
     12,
     1u,
     10,
     10,
     3,
     1u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     16,
     0,
     45,
     1},
    {"online ready",
     {send_speed_speed, 0},
     12,
     1u,
     10,
     10,
     3,
     1u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     1u,
     false,
     0,
     16,
     2,
     46,
     6},
    {"online received",
     {send_speed_speed, 0},
     12,
     0u,
     10,
     10,
     3,
     1u,
     {send_speed_game, 0},
     {send_speed_online, 0},
     0u,
     false,
     0,
     18,
     2,
     52,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SendSpeedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SendSpeedChange send_speed_changes[] = {
    {send_speed_speed, 20, 0x0b}, {send_speed_speed, 24, 0x0b}, {send_speed_speed, 20, 0x0a},
    {send_speed_speed, 24, 0x0a}, {send_speed_speed, 20, 0x07}, {send_speed_speed, 24, 0x07},
    {send_speed_speed, 20, 0x0c}, {send_speed_speed, 24, 0x0c}, {send_speed_speed, 20, 0x0c},
    {send_speed_speed, 24, 0x0c}, {send_speed_speed, 20, 0x14}, {send_speed_speed, 24, 0x14},
    {send_speed_speed, 20, 0x00}, {send_speed_speed, 24, 0x00}, {send_speed_speed, 20, 0x01},
    {send_speed_speed, 24, 0x01}, {send_speed_speed, 20, 0x0c}, {send_speed_speed, 24, 0x0c},
    {send_speed_speed, 20, 0x0c}, {send_speed_speed, 24, 0x0c},
};

enum SendSpeedCalled : uint8_t {
    send_speed_calls_launched,
    send_speed_calls_kind,
    send_speed_calls_lookup,
    send_speed_calls_chat,
    send_speed_calls_sender,
    send_speed_calls_broadcast
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendSpeedCall {
    SendSpeedCalled called{};
    uint8_t argument_count{};
    SendSpeedRef arguments[4]{};
    SendSpeedRef result{};
};

inline constexpr SendSpeedCall send_speed_calls[] = {
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_launched, 0, {}, {-1, 1}},
    {send_speed_calls_launched, 0, {}, {-1, 1}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
    {send_speed_calls_sender, 2, {{-2, 0}, {-1, 3}}, {-1, 77}},
    {send_speed_calls_broadcast, 3, {{-1, 77}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {send_speed_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {send_speed_calls_lookup, 1, {{-3, 0}}, {send_speed_label, 0}},
    {send_speed_calls_chat, 4, {{-2, 0}, {-1, 2}, {-1, 0}, {-1, 10}}, {-1, 0}},
};
// End of reference cases vkkzwpgjxv.

/// The message line and record each case handed on, as the program's call log shows them.
struct SpeedSent {
    const char* line{};
    std::array<uint8_t, 3> record{};
};

constexpr SpeedSent send_speed_sent[] = {
    {"Spd  +1\n", {0x18, 1, 0x0b}},
    {"Nrm", {0x18, 1, 0x0a}},
    {"Spd   -3\n", {0x18, 1, 0x07}},
    {"Spd  +2\n", {}},
    {"Spd  +2\n", {}},
    {nullptr, {}},
    {"Spd  +10\n", {0x18, 1, 0x14}},
    {"Spd   -10\n", {0x18, 1, 0x00}},
    {"Spd   -9\n", {0x18, 1, 0x01}},
    {nullptr, {}},
    {"Spd  +2\n", {0x18, 1, 0x0c}},
    {"Spd  +2\n", {}},
};
static_assert(std::size(send_speed_sent) == std::size(send_speed_cases));

/// Store, announce and send each requested speed in the order the program does.
void send() {
    constexpr uint32_t sender_id = 77;
    for (std::size_t index = 0; index != std::size(send_speed_cases); ++index) {
        const auto& row = send_speed_cases[index];
        const auto calls = std::span(send_speed_calls).subspan(row.first_call, row.call_count);

        struct Fake {
            std::span<const SendSpeedCall> calls;
            std::size_t next{};
            bool online{};
            std::string line{};
            std::vector<uint8_t> record{};
            uint32_t sender{};

            /// The next expected call, checked against the program's order.
            const SendSpeedCall& expect(SendSpeedCalled called) {
                OA_CHECK(next < calls.size());
                const auto& call = calls[std::min(next, calls.size() - 1)];
                OA_CHECK(call.called == called);
                ++next;
                return call;
            }
        } fake{calls};

        // The launch test passes only when the launch, the online byte and a zero ready word agree.
        fake.online = !calls.empty() && calls[0].called == send_speed_calls_launched &&
                      calls[0].result.offset != 0 && row.online_fixed != 0 && row.online_ready == 0;
        KingdomsGame game{};
        game.match_phase = row.game_match_phase;
        game.send_enable = 1;
        game.players[0].occupied = 1;
        game.players[0].status = 1;
        game.players[0].directplay_id = sender_id;
        RecordSession session{game};
        session.queued = true;
        session.hooks.context = &fake;
        session.hooks.flush = [](void*, uint32_t) {};
        session.hooks.enqueue = [](void* context, uint32_t id, std::span<const uint8_t> packet) {
            auto& f = *static_cast<Fake*>(context);
            (void)f.expect(send_speed_calls_sender);
            const auto& call = f.expect(send_speed_calls_broadcast);
            OA_CHECK(call.arguments[0].offset == id);
            OA_CHECK(call.arguments[2].offset == static_cast<int64_t>(packet.size()));
            f.record.assign(packet.begin(), packet.end());
            f.sender = id;
            return 1u;
        };
        sim::core::commands::GameSpeed speed{};
        speed.target = row.speed_target;
        speed.live = row.speed_live;
        const auto before = speed;
        SpeedHooks hooks{};
        hooks.context = &fake;
        hooks.online_speed_fixed = [](void* context) {
            auto& f = *static_cast<Fake*>(context);
            (void)f.expect(send_speed_calls_launched);
            return f.online;
        };
        hooks.mission_kind = [](void* context) {
            auto& f = *static_cast<Fake*>(context);
            return static_cast<int32_t>(f.expect(send_speed_calls_kind).result.offset);
        };
        hooks.lookup_text = [](void* context, const char* key) {
            auto& f = *static_cast<Fake*>(context);
            (void)f.expect(send_speed_calls_lookup);
            // The program's lookup answered with the case's label: these two words.
            return std::string_view(key) == "Game Speed Normal" ? "Nrm" : "Spd";
        };
        hooks.post_text =
            [](void* context, const char* line, uint32_t kind, uint32_t code, uint8_t seat) {
                auto& f = *static_cast<Fake*>(context);
                const auto& call = f.expect(send_speed_calls_chat);
                OA_CHECK(call.arguments[1].offset == kind);
                OA_CHECK(call.arguments[2].offset == code);
                OA_CHECK(call.arguments[3].offset == seat);
                f.line = line;
            };
        net_send_speed(session, speed, row.value, row.send != 0, hooks);
        OA_CHECK(fake.next == calls.size());
        auto expected = before;
        auto* bytes = reinterpret_cast<uint8_t*>(&expected);
        for (const auto& change :
             std::span(send_speed_changes).subspan(row.first_change, row.change_count))
            bytes[change.offset] = change.value;
        OA_CHECK(std::memcmp(&expected, &speed, sizeof speed) == 0);
        const auto& sent = send_speed_sent[index];
        OA_CHECK(fake.line == (sent.line ? sent.line : ""));
        const bool broadcast = sent.record[0] != 0;
        OA_CHECK(fake.record.size() == (broadcast ? 3u : 0u));
        if (broadcast)
            OA_CHECK(std::ranges::equal(fake.record, sent.record));
    }
}
} // namespace speed_checks

/// Run the local control, colour, pause, speed and rejection cases.
void test_seats() {
    seat_checks::toggle();
    seat_checks::logo();
    seat_checks::select_seat();
    seat_checks::pause();
    speed_checks::send();
    seat_checks::reject();
}

// Reference cases, generated: set gxsgwgngtp, 4 cases. Do not edit by hand.
enum BadSubtypeBuffer : int8_t { bad_subtype_object, bad_subtype_packet };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BadSubtypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BadSubtypeCase {
    BadSubtypeRef object_ptr{};
    BadSubtypeRef packet_ptr{};
    uint8_t packet_subtype{};
    /// Index into bad_subtype_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BadSubtypeCase bad_subtype_cases[] = {
    {{bad_subtype_object, 0}, {bad_subtype_packet, 0}, 1u, 0, 1},
    {{bad_subtype_object, 0}, {bad_subtype_packet, 0}, 2u, 1, 1},
    {{bad_subtype_object, 0}, {bad_subtype_packet, 0}, 255u, 2, 1},
    {{bad_subtype_object, 0}, {bad_subtype_packet, 0}, 0u, 3, 1},
};

enum BadSubtypeCalled : uint8_t { bad_subtype_calls_message };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BadSubtypeCall {
    BadSubtypeCalled called{};
    uint8_t argument_count{};
    BadSubtypeRef arguments[2]{};
    BadSubtypeRef result{};
};

inline constexpr BadSubtypeCall bad_subtype_calls[] = {
    {bad_subtype_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {bad_subtype_calls_message, 2, {{-3, 0}, {-1, 2}}, {-1, 0}},
    {bad_subtype_calls_message, 2, {{-3, 0}, {-1, 255}}, {-1, 0}},
    {bad_subtype_calls_message, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gxsgwgngtp.

// Reference cases, generated: set gpnwvnntrp, 10 cases. Do not edit by hand.
enum ChunkReceivedBuffer : int8_t {
    chunk_received_object,
    chunk_received_packet,
    chunk_received_data
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChunkReceivedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChunkReceivedCase {
    ChunkReceivedRef object_ptr{};
    ChunkReceivedRef packet_ptr{};
    uint32_t object_total{};
    uint32_t object_offset{};
    ChunkReceivedRef object_content{};
    uint8_t object_name[12]{};
    uint8_t packet_subtype{};
    uint32_t packet_total{};
    uint16_t packet_count{};
    uint8_t packet_text[8]{};
    /// Index into chunk_received_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chunk_received_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChunkReceivedCase chunk_received_cases[] = {
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     4294967295u,
     0u,
     {-1, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     7u,
     7u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     0,
     14,
     0,
     9},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     4294967295u,
     0u,
     {-1, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     9u,
     5u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     14,
     12,
     9,
     3},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     9u,
     5u,
     {chunk_received_data, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     55u,
     4u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     26,
     5,
     12,
     7},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     8u,
     6u,
     {chunk_received_data, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     55u,
     3u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     31,
     0,
     19,
     1},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     7u,
     2u,
     {chunk_received_data, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     55u,
     3u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     31,
     4,
     20,
     1},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     8u,
     2u,
     {chunk_received_data, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     1u,
     55u,
     2u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     35,
     0,
     21,
     1},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     8u,
     0u,
     {chunk_received_data, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     2u,
     55u,
     0u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     35,
     0,
     22,
     2},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     4294967295u,
     0u,
     {-1, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     0u,
     0u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     35,
     6,
     24,
     9},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     4294967295u,
     0u,
     {-1, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     3u,
     4u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     41,
     6,
     33,
     3},
    {{chunk_received_object, 0},
     {chunk_received_packet, 0},
     4294967295u,
     0u,
     {-1, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     3u,
     1024u,
     512u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u},
     47,
     15,
     36,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChunkReceivedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChunkReceivedChange chunk_received_changes[] = {
    {chunk_received_object, 8, 0x07},  {chunk_received_object, 9, 0x00},
    {chunk_received_object, 10, 0x00}, {chunk_received_object, 11, 0x00},
    {chunk_received_object, 12, 0x07}, {chunk_received_object, 17, 0x15},
    {chunk_received_object, 19, 0x38}, {chunk_received_data, 0, 0x41},
    {chunk_received_data, 1, 0x42},    {chunk_received_data, 2, 0x43},
    {chunk_received_data, 3, 0x44},    {chunk_received_data, 4, 0x45},
    {chunk_received_data, 5, 0x46},    {chunk_received_data, 6, 0x47},
    {chunk_received_object, 8, 0x09},  {chunk_received_object, 9, 0x00},
    {chunk_received_object, 10, 0x00}, {chunk_received_object, 11, 0x00},
    {chunk_received_object, 12, 0x05}, {chunk_received_object, 17, 0x15},
    {chunk_received_object, 19, 0x38}, {chunk_received_data, 0, 0x41},
    {chunk_received_data, 1, 0x42},    {chunk_received_data, 2, 0x43},
    {chunk_received_data, 3, 0x44},    {chunk_received_data, 4, 0x45},
    {chunk_received_object, 12, 0x09}, {chunk_received_data, 5, 0x41},
    {chunk_received_data, 6, 0x42},    {chunk_received_data, 7, 0x43},
    {chunk_received_data, 8, 0x44},    {chunk_received_object, 12, 0x05},
    {chunk_received_data, 2, 0x41},    {chunk_received_data, 3, 0x42},
    {chunk_received_data, 4, 0x43},    {chunk_received_object, 8, 0x00},
    {chunk_received_object, 9, 0x00},  {chunk_received_object, 10, 0x00},
    {chunk_received_object, 11, 0x00}, {chunk_received_object, 17, 0x15},
    {chunk_received_object, 19, 0x38}, {chunk_received_object, 8, 0x03},
    {chunk_received_object, 9, 0x00},  {chunk_received_object, 10, 0x00},
    {chunk_received_object, 11, 0x00}, {chunk_received_object, 17, 0x15},
    {chunk_received_object, 19, 0x38}, {chunk_received_object, 8, 0x00},
    {chunk_received_object, 9, 0x04},  {chunk_received_object, 10, 0x00},
    {chunk_received_object, 11, 0x00}, {chunk_received_object, 13, 0x02},
    {chunk_received_object, 17, 0x15}, {chunk_received_object, 19, 0x38},
    {chunk_received_data, 0, 0x41},    {chunk_received_data, 1, 0x42},
    {chunk_received_data, 2, 0x43},    {chunk_received_data, 3, 0x44},
    {chunk_received_data, 4, 0x45},    {chunk_received_data, 5, 0x46},
    {chunk_received_data, 6, 0x47},    {chunk_received_data, 7, 0x48},
};

enum ChunkReceivedCalled : uint8_t {
    chunk_received_calls_message,
    chunk_received_calls_allocate,
    chunk_received_calls_trim,
    chunk_received_calls_mkdir,
    chunk_received_calls_output,
    chunk_received_calls_write,
    chunk_received_calls_close,
    chunk_received_calls_stop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChunkReceivedCall {
    ChunkReceivedCalled called{};
    uint8_t argument_count{};
    ChunkReceivedRef arguments[3]{};
    ChunkReceivedRef result{};
};

inline constexpr ChunkReceivedCall chunk_received_calls[] = {
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_allocate, 1, {{-1, 7}}, {chunk_received_data, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_trim, 1, {{-2, 0}}, {-1, 0}},
    {chunk_received_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {chunk_received_calls_output, 1, {{chunk_received_object, 20}}, {-1, 44}},
    {chunk_received_calls_write, 3, {{-1, 44}, {chunk_received_data, 0}, {-1, 7}}, {-1, 0}},
    {chunk_received_calls_close, 1, {{-1, 44}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_allocate, 1, {{-1, 9}}, {chunk_received_data, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_trim, 1, {{-2, 0}}, {-1, 0}},
    {chunk_received_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {chunk_received_calls_output, 1, {{chunk_received_object, 20}}, {-1, 44}},
    {chunk_received_calls_write, 3, {{-1, 44}, {chunk_received_data, 0}, {-1, 9}}, {-1, 0}},
    {chunk_received_calls_close, 1, {{-1, 44}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_stop, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_allocate, 1, {{-1, 0}}, {chunk_received_data, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_trim, 1, {{-2, 0}}, {-1, 0}},
    {chunk_received_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {chunk_received_calls_output, 1, {{chunk_received_object, 20}}, {-1, 44}},
    {chunk_received_calls_write, 3, {{-1, 44}, {chunk_received_data, 0}, {-1, 0}}, {-1, 0}},
    {chunk_received_calls_close, 1, {{-1, 44}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_allocate, 1, {{-1, 3}}, {chunk_received_data, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {chunk_received_calls_allocate, 1, {{-1, 1024}}, {chunk_received_data, 0}},
    {chunk_received_calls_message, 1, {{-3, 0}}, {-1, 0}},
};
// End of reference cases gpnwvnntrp.

// Reference cases, generated: set tysxwwpkqn, 6 cases. Do not edit by hand.
enum ChunkSentBuffer : int8_t { chunk_sent_object, chunk_sent_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChunkSentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChunkSentCase {
    ChunkSentRef object_ptr{};
    uint32_t object_peer{};
    ChunkSentRef object_content{};
    uint32_t object_total{};
    uint32_t object_offset{};
    /// Index into chunk_sent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chunk_sent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChunkSentCase chunk_sent_cases[] = {
    {{chunk_sent_object, 0}, 9876u, {chunk_sent_data, 0}, 513u, 0u, 0, 1, 0, 2},
    {{chunk_sent_object, 0}, 9876u, {chunk_sent_data, 0}, 512u, 0u, 1, 1, 2, 2},
    {{chunk_sent_object, 0}, 9876u, {chunk_sent_data, 0}, 519u, 512u, 2, 1, 4, 2},
    {{chunk_sent_object, 0}, 9876u, {chunk_sent_data, 0}, 0u, 0u, 3, 0, 6, 2},
    {{chunk_sent_object, 0}, 9876u, {chunk_sent_data, 0}, 4u, 3u, 3, 1, 8, 2},
    {{chunk_sent_object, 0}, 9876u, {chunk_sent_data, 0}, 511u, 0u, 4, 2, 10, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChunkSentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChunkSentChange chunk_sent_changes[] = {
    {chunk_sent_object, 17, 0x02},
    {chunk_sent_object, 17, 0x02},
    {chunk_sent_object, 16, 0x07},
    {chunk_sent_object, 16, 0x04},
    {chunk_sent_object, 16, 0xff},
    {chunk_sent_object, 17, 0x01},
};

enum ChunkSentCalled : uint8_t { chunk_sent_calls_sender, chunk_sent_calls_directed };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChunkSentCall {
    ChunkSentCalled called{};
    uint8_t argument_count{};
    ChunkSentRef arguments[4]{};
    ChunkSentRef result{};
};

inline constexpr ChunkSentCall chunk_sent_calls[] = {
    {chunk_sent_calls_sender, 0, {}, {-1, 1234}},
    {chunk_sent_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {chunk_sent_calls_sender, 0, {}, {-1, 1234}},
    {chunk_sent_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {chunk_sent_calls_sender, 0, {}, {-1, 1234}},
    {chunk_sent_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {chunk_sent_calls_sender, 0, {}, {-1, 1234}},
    {chunk_sent_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {chunk_sent_calls_sender, 0, {}, {-1, 1234}},
    {chunk_sent_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {chunk_sent_calls_sender, 0, {}, {-1, 1234}},
    {chunk_sent_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
};
// End of reference cases tysxwwpkqn.

// Reference cases, generated: set gjknhkzxmw, 1 case. Do not edit by hand.
struct ClearSlotsCase {
    uint32_t slot0{};
    uint32_t slot1{};
    uint32_t slot2{};
    uint32_t slot3{};
    uint32_t slot4{};
    uint32_t slot5{};
    uint32_t slot6{};
    uint32_t slot7{};
    uint32_t slot8{};
    uint32_t slot9{};
    uint32_t slot10{};
    bool slot0_written{};
    uint32_t slot0_after{};
    bool slot1_written{};
    uint32_t slot1_after{};
    bool slot2_written{};
    uint32_t slot2_after{};
    bool slot3_written{};
    uint32_t slot3_after{};
    bool slot4_written{};
    uint32_t slot4_after{};
    bool slot5_written{};
    uint32_t slot5_after{};
    bool slot6_written{};
    uint32_t slot6_after{};
    bool slot7_written{};
    uint32_t slot7_after{};
    bool slot8_written{};
    uint32_t slot8_after{};
    bool slot9_written{};
    uint32_t slot9_after{};
    bool slot10_written{};
    uint32_t slot10_after{};
};

inline constexpr ClearSlotsCase clear_slots_cases[] = {
    {100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u,  110u,
     true, 0u,   true, 0u,   true, 0u,   true, 0u,   true, 0u,    true,
     0u,   true, 0u,   true, 0u,   true, 0u,   true, 0u,   false, 0},
};
// End of reference cases gjknhkzxmw.

// Reference cases, generated: set hktpjwkhys, 9 cases. Do not edit by hand.
enum DispatchFileBuffer : int8_t { dispatch_file_packet, dispatch_file_object, dispatch_file_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DispatchFileCase {
    DispatchFileRef packet_ptr{};
    uint8_t slot{};
    uint8_t packet_type{};
    uint16_t packet_size{};
    uint8_t packet_subtype{};
    uint8_t packet_path[16]{};
    DispatchFileRef slot9{};
    /// Index into dispatch_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DispatchFileCase dispatch_file_cases[] = {
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {97u, 58u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     0,
     4},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {97u, 46u, 46u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     4,
     4},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {92u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     8,
     4},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {47u, 102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     12,
     5},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {110u, 111u, 46u, 116u, 110u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     17,
     5},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     22,
     4},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     3u,
     {120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     26,
     1},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     1u,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {dispatch_file_object, 0},
     27,
     1},
    {{dispatch_file_packet, 0},
     9u,
     46u,
     260u,
     3u,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {dispatch_file_object, 0},
     28,
     1},
};

enum DispatchFileCalled : uint8_t {
    dispatch_file_calls_open,
    dispatch_file_calls_close,
    dispatch_file_calls_target,
    dispatch_file_calls_sender,
    dispatch_file_calls_directed,
    dispatch_file_calls_message,
    dispatch_file_calls_allocate,
    dispatch_file_calls_construct,
    dispatch_file_calls_existing
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchFileCall {
    DispatchFileCalled called{};
    uint8_t argument_count{};
    DispatchFileRef arguments[4]{};
    DispatchFileRef result{};
};

inline constexpr DispatchFileCall dispatch_file_calls[] = {
    {dispatch_file_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {dispatch_file_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {dispatch_file_calls_sender, 0, {}, {-1, 1234}},
    {dispatch_file_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 8}}, {-1, 1}},
    {dispatch_file_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {dispatch_file_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {dispatch_file_calls_sender, 0, {}, {-1, 1234}},
    {dispatch_file_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 8}}, {-1, 1}},
    {dispatch_file_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {dispatch_file_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {dispatch_file_calls_sender, 0, {}, {-1, 1234}},
    {dispatch_file_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 8}}, {-1, 1}},
    {dispatch_file_calls_open, 1, {{dispatch_file_packet, 4}}, {-1, 0}},
    {dispatch_file_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {dispatch_file_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {dispatch_file_calls_sender, 0, {}, {-1, 1234}},
    {dispatch_file_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 8}}, {-1, 1}},
    {dispatch_file_calls_open, 1, {{dispatch_file_packet, 4}}, {-1, 0}},
    {dispatch_file_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {dispatch_file_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {dispatch_file_calls_sender, 0, {}, {-1, 1234}},
    {dispatch_file_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 8}}, {-1, 1}},
    {dispatch_file_calls_open, 1, {{dispatch_file_packet, 4}}, {-1, 33}},
    {dispatch_file_calls_close, 1, {{-1, 33}}, {-1, 0}},
    {dispatch_file_calls_allocate, 1, {{-1, 20}}, {dispatch_file_object, 0}},
    {dispatch_file_calls_construct,
     3,
     {{dispatch_file_object, 0}, {dispatch_file_packet, 4}, {-1, 9}},
     {dispatch_file_object, 0}},
    {dispatch_file_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {dispatch_file_calls_existing,
     2,
     {{dispatch_file_object, 0}, {dispatch_file_packet, 0}},
     {-1, 0}},
    {dispatch_file_calls_existing,
     2,
     {{dispatch_file_object, 0}, {dispatch_file_packet, 0}},
     {-1, 0}},
};
// End of reference cases hktpjwkhys.

// Reference cases, generated: set srwzpsvtvs, 2 cases. Do not edit by hand.
enum DropSlotsBuffer : int8_t {
    drop_slots_first,
    drop_slots_other,
    drop_slots_last,
    drop_slots_data
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropSlotsCase {
    uint32_t first_total{};
    uint32_t first_offset{};
    uint32_t first_peer{};
    DropSlotsRef first_content{};
    uint32_t other_total{};
    uint32_t other_offset{};
    uint32_t last_total{};
    uint32_t last_offset{};
    uint32_t last_peer{};
    DropSlotsRef last_content{};
    DropSlotsRef slot0{};
    DropSlotsRef slot5{};
    DropSlotsRef slot9{};
    /// Index into drop_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DropSlotsCase drop_slots_cases[] = {
    {1u,
     1u,
     9876u,
     {drop_slots_data, 0},
     1u,
     1u,
     1u,
     1u,
     9876u,
     {drop_slots_data, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0},
    {4u,
     4u,
     9876u,
     {drop_slots_data, 0},
     6u,
     6u,
     4u,
     4u,
     9876u,
     {drop_slots_data, 0},
     {drop_slots_first, 0},
     {drop_slots_other, 0},
     {drop_slots_last, 0},
     0,
     3},
};

enum DropSlotsCalled : uint8_t { drop_slots_calls_drop_send, drop_slots_calls_drop_recv };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropSlotsCall {
    DropSlotsCalled called{};
    uint8_t argument_count{};
    DropSlotsRef arguments[2]{};
    DropSlotsRef result{};
};

inline constexpr DropSlotsCall drop_slots_calls[] = {
    {drop_slots_calls_drop_send, 2, {{drop_slots_first, 0}, {-1, 1}}, {-1, 0}},
    {drop_slots_calls_drop_recv, 2, {{drop_slots_other, 0}, {-1, 1}}, {-1, 0}},
    {drop_slots_calls_drop_send, 2, {{drop_slots_last, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases srwzpsvtvs.

// Reference cases, generated: set khstqsgsts, 2 cases. Do not edit by hand.
enum EndRecvBuffer : int8_t { end_recv_object, end_recv_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndRecvRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndRecvCase {
    EndRecvRef object_ptr{};
    EndRecvRef object_content{};
    /// Index into end_recv_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndRecvCase end_recv_cases[] = {
    {{end_recv_object, 0}, {-1, 0}, 0, 1},
    {{end_recv_object, 0}, {end_recv_data, 0}, 1, 1},
};

enum EndRecvCalled : uint8_t { end_recv_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndRecvCall {
    EndRecvCalled called{};
    uint8_t argument_count{};
    EndRecvRef arguments[1]{};
    EndRecvRef result{};
};

inline constexpr EndRecvCall end_recv_calls[] = {
    {end_recv_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {end_recv_calls_release, 1, {{end_recv_data, 0}}, {-1, 0}},
};
// End of reference cases khstqsgsts.

// Reference cases, generated: set vhnyvgsxjz, 2 cases. Do not edit by hand.
enum EndSendBuffer : int8_t { end_send_object, end_send_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndSendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndSendCase {
    EndSendRef object_ptr{};
    EndSendRef object_content{};
    /// Index into end_send_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndSendCase end_send_cases[] = {
    {{end_send_object, 0}, {-1, 0}, 0, 0},
    {{end_send_object, 0}, {end_send_data, 0}, 0, 1},
};

enum EndSendCalled : uint8_t { end_send_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndSendCall {
    EndSendCalled called{};
    uint8_t argument_count{};
    EndSendRef arguments[1]{};
    EndSendRef result{};
};

inline constexpr EndSendCall end_send_calls[] = {
    {end_send_calls_release, 1, {{end_send_data, 0}}, {-1, 0}},
};
// End of reference cases vhnyvgsxjz.

// Reference cases, generated: set qxwpqmykwq, 1 case. Do not edit by hand.
enum RequestSlotBuffer : int8_t { request_slot_path, request_slot_seat, request_slot_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RequestSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RequestSlotCase {
    RequestSlotRef path_ptr{};
    RequestSlotRef seat_ptr{};
    uint8_t path_name[12]{};
    uint32_t seat_id{};
    uint8_t seat_status{};
    uint8_t seat_index{};
    RequestSlotRef slot9{};
    /// Index into request_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RequestSlotCase request_slot_cases[] = {
    {{request_slot_path, 0},
     {request_slot_seat, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     9876u,
     3u,
     9u,
     {-1, 0},
     0,
     5},
};

enum RequestSlotCalled : uint8_t {
    request_slot_calls_allocate,
    request_slot_calls_peer,
    request_slot_calls_message,
    request_slot_calls_sender,
    request_slot_calls_directed
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RequestSlotCall {
    RequestSlotCalled called{};
    uint8_t argument_count{};
    RequestSlotRef arguments[4]{};
    RequestSlotRef result{};
};

inline constexpr RequestSlotCall request_slot_calls[] = {
    {request_slot_calls_allocate, 1, {{-1, 280}}, {request_slot_object, 0}},
    {request_slot_calls_peer, 1, {{request_slot_seat, 0}}, {-1, 9876}},
    {request_slot_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {request_slot_calls_sender, 0, {}, {-1, 1234}},
    {request_slot_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 260}}, {-1, 1}},
};
// End of reference cases qxwpqmykwq.

// Reference cases, generated: set mjhmpywrgq, 6 cases. Do not edit by hand.
enum SlotPendingBuffer : int8_t {
    slot_pending_first,
    slot_pending_other,
    slot_pending_last,
    slot_pending_data
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotPendingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SlotPendingCase {
    uint32_t first_total{};
    uint32_t first_offset{};
    uint32_t first_peer{};
    SlotPendingRef first_content{};
    uint32_t other_total{};
    uint32_t other_offset{};
    uint32_t last_total{};
    uint32_t last_offset{};
    uint32_t last_peer{};
    SlotPendingRef last_content{};
    SlotPendingRef slot0{};
    SlotPendingRef slot5{};
    SlotPendingRef slot9{};
    uint8_t result{};
};

inline constexpr SlotPendingCase slot_pending_cases[] = {
    {1u,
     1u,
     9876u,
     {slot_pending_data, 0},
     1u,
     1u,
     1u,
     1u,
     9876u,
     {slot_pending_data, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u},
    {4u,
     4u,
     9876u,
     {slot_pending_data, 0},
     6u,
     6u,
     4u,
     4u,
     9876u,
     {slot_pending_data, 0},
     {slot_pending_first, 0},
     {slot_pending_other, 0},
     {slot_pending_last, 0},
     0u},
    {4u,
     4u,
     9876u,
     {slot_pending_data, 0},
     1u,
     1u,
     8u,
     1u,
     9876u,
     {slot_pending_data, 0},
     {slot_pending_first, 0},
     {-1, 0},
     {slot_pending_last, 0},
     1u},
    {9u,
     2u,
     9876u,
     {slot_pending_data, 0},
     10u,
     3u,
     4u,
     2u,
     9876u,
     {slot_pending_data, 0},
     {slot_pending_first, 0},
     {slot_pending_other, 0},
     {slot_pending_last, 0},
     1u},
    {1u,
     1u,
     9876u,
     {slot_pending_data, 0},
     7u,
     2u,
     1u,
     1u,
     9876u,
     {slot_pending_data, 0},
     {-1, 0},
     {slot_pending_other, 0},
     {-1, 0},
     1u},
    {3u,
     2u,
     9876u,
     {slot_pending_data, 0},
     7u,
     2u,
     9u,
     2u,
     9876u,
     {slot_pending_data, 0},
     {slot_pending_first, 0},
     {slot_pending_other, 0},
     {slot_pending_last, 0},
     1u},
};
// End of reference cases mjhmpywrgq.

// Reference cases, generated: set tzzjhnmjgs, 9 cases. Do not edit by hand.
enum SlotProgressBuffer : int8_t {
    slot_progress_first,
    slot_progress_other,
    slot_progress_last,
    slot_progress_data
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotProgressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SlotProgressCase {
    uint32_t first_total{};
    uint32_t first_offset{};
    uint32_t first_peer{};
    SlotProgressRef first_content{};
    uint32_t other_total{};
    uint32_t other_offset{};
    uint32_t last_total{};
    uint32_t last_offset{};
    uint32_t last_peer{};
    SlotProgressRef last_content{};
    SlotProgressRef slot0{};
    SlotProgressRef slot5{};
    SlotProgressRef slot9{};
    uint8_t result{};
};

inline constexpr SlotProgressCase slot_progress_cases[] = {
    {1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     1u,
     1u,
     1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     100u},
    {4u,
     4u,
     9876u,
     {slot_progress_data, 0},
     6u,
     6u,
     4u,
     4u,
     9876u,
     {slot_progress_data, 0},
     {slot_progress_first, 0},
     {slot_progress_other, 0},
     {slot_progress_last, 0},
     100u},
    {4u,
     4u,
     9876u,
     {slot_progress_data, 0},
     1u,
     1u,
     8u,
     1u,
     9876u,
     {slot_progress_data, 0},
     {slot_progress_first, 0},
     {-1, 0},
     {slot_progress_last, 0},
     12u},
    {9u,
     2u,
     9876u,
     {slot_progress_data, 0},
     10u,
     3u,
     4u,
     2u,
     9876u,
     {slot_progress_data, 0},
     {slot_progress_first, 0},
     {slot_progress_other, 0},
     {slot_progress_last, 0},
     22u},
    {1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     7u,
     2u,
     1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     {-1, 0},
     {slot_progress_other, 0},
     {-1, 0},
     28u},
    {3u,
     2u,
     9876u,
     {slot_progress_data, 0},
     7u,
     2u,
     9u,
     2u,
     9876u,
     {slot_progress_data, 0},
     {slot_progress_first, 0},
     {slot_progress_other, 0},
     {slot_progress_last, 0},
     22u},
    {1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     4294967295u,
     0u,
     1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     {-1, 0},
     {slot_progress_other, 0},
     {-1, 0},
     0u},
    {1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     90000000u,
     88000000u,
     1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     {-1, 0},
     {slot_progress_other, 0},
     {-1, 0},
     2u},
    {1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     100u,
     99u,
     1u,
     1u,
     9876u,
     {slot_progress_data, 0},
     {-1, 0},
     {slot_progress_other, 0},
     {-1, 0},
     99u},
};
// End of reference cases tzzjhnmjgs.

// Reference cases, generated: set syvvqyymtq, 1 case. Do not edit by hand.
enum StartRecvBuffer : int8_t { start_recv_object, start_recv_path, start_recv_seat };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRecvRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartRecvCase {
    StartRecvRef object_ptr{};
    StartRecvRef path_ptr{};
    StartRecvRef seat_ptr{};
    uint8_t path_name[12]{};
    uint32_t seat_id{};
    uint8_t seat_status{};
    uint8_t seat_index{};
    StartRecvRef result{};
    /// Index into start_recv_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_recv_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartRecvCase start_recv_cases[] = {
    {{start_recv_object, 0},
     {start_recv_path, 0},
     {start_recv_seat, 0},
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     9876u,
     3u,
     9u,
     {start_recv_object, 0},
     0,
     16,
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartRecvChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartRecvChange start_recv_changes[] = {
    {start_recv_object, 4, 0x94},
    {start_recv_object, 5, 0x26},
    {start_recv_object, 8, 0xff},
    {start_recv_object, 9, 0xff},
    {start_recv_object, 10, 0xff},
    {start_recv_object, 11, 0xff},
    {start_recv_object, 20, 0x6d},
    {start_recv_object, 21, 0x61},
    {start_recv_object, 22, 0x70},
    {start_recv_object, 23, 0x73},
    {start_recv_object, 24, 0x5c},
    {start_recv_object, 25, 0x61},
    {start_recv_object, 26, 0x2e},
    {start_recv_object, 27, 0x74},
    {start_recv_object, 28, 0x6e},
    {start_recv_object, 29, 0x74},
};

enum StartRecvCalled : uint8_t {
    start_recv_calls_peer,
    start_recv_calls_message,
    start_recv_calls_sender,
    start_recv_calls_directed
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartRecvCall {
    StartRecvCalled called{};
    uint8_t argument_count{};
    StartRecvRef arguments[4]{};
    StartRecvRef result{};
};

inline constexpr StartRecvCall start_recv_calls[] = {
    {start_recv_calls_peer, 1, {{start_recv_seat, 0}}, {-1, 9876}},
    {start_recv_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {start_recv_calls_sender, 0, {}, {-1, 1234}},
    {start_recv_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 260}}, {-1, 1}},
};
// End of reference cases syvvqyymtq.

// Reference cases, generated: set npmshqhgnw, 4 cases. Do not edit by hand.
enum StartSendBuffer : int8_t { start_send_object, start_send_path, start_send_data };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartSendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartSendCase {
    StartSendRef object_ptr{};
    StartSendRef path_ptr{};
    uint8_t slot{};
    uint8_t path_name[12]{};
    StartSendRef result{};
    /// Index into start_send_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_send_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartSendCase start_send_cases[] = {
    {{start_send_object, 0},
     {start_send_path, 0},
     9u,
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     {start_send_object, 0},
     0,
     6,
     0,
     9},
    {{start_send_object, 0},
     {start_send_path, 0},
     9u,
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     {start_send_object, 0},
     6,
     6,
     9,
     9},
    {{start_send_object, 0},
     {start_send_path, 0},
     9u,
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     {start_send_object, 0},
     12,
     4,
     18,
     9},
    {{start_send_object, 0},
     {start_send_path, 0},
     9u,
     {109u, 97u, 112u, 115u, 92u, 97u, 46u, 116u, 110u, 116u, 0u, 0u},
     {start_send_object, 0},
     16,
     6,
     27,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartSendChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartSendChange start_send_changes[] = {
    {start_send_object, 4, 0x94},  {start_send_object, 5, 0x26},  {start_send_object, 9, 0x12},
    {start_send_object, 11, 0x38}, {start_send_object, 12, 0x07}, {start_send_object, 16, 0x07},
    {start_send_object, 4, 0x94},  {start_send_object, 5, 0x26},  {start_send_object, 9, 0x12},
    {start_send_object, 11, 0x38}, {start_send_object, 13, 0x04}, {start_send_object, 17, 0x02},
    {start_send_object, 4, 0x94},  {start_send_object, 5, 0x26},  {start_send_object, 9, 0x12},
    {start_send_object, 11, 0x38}, {start_send_object, 4, 0x94},  {start_send_object, 5, 0x26},
    {start_send_object, 9, 0x12},  {start_send_object, 11, 0x38}, {start_send_object, 13, 0x04},
    {start_send_object, 17, 0x02},
};

enum StartSendCalled : uint8_t {
    start_send_calls_target,
    start_send_calls_open,
    start_send_calls_size,
    start_send_calls_allocate,
    start_send_calls_read,
    start_send_calls_close,
    start_send_calls_message,
    start_send_calls_sender,
    start_send_calls_directed
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartSendCall {
    StartSendCalled called{};
    uint8_t argument_count{};
    StartSendRef arguments[4]{};
    StartSendRef result{};
};

inline constexpr StartSendCall start_send_calls[] = {
    {start_send_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {start_send_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {start_send_calls_open, 1, {{start_send_path, 0}}, {-1, 33}},
    {start_send_calls_size, 1, {{-1, 33}}, {-1, 7}},
    {start_send_calls_allocate, 2, {{-3, 0}, {-1, 7}}, {start_send_data, 0}},
    {start_send_calls_read, 3, {{-1, 33}, {start_send_data, 0}, {-1, 7}}, {-1, 7}},
    {start_send_calls_close, 1, {{-1, 33}}, {-1, 0}},
    {start_send_calls_sender, 0, {}, {-1, 1234}},
    {start_send_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {start_send_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {start_send_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {start_send_calls_open, 1, {{start_send_path, 0}}, {-1, 33}},
    {start_send_calls_size, 1, {{-1, 33}}, {-1, 1024}},
    {start_send_calls_allocate, 2, {{-3, 0}, {-1, 1024}}, {start_send_data, 0}},
    {start_send_calls_read, 3, {{-1, 33}, {start_send_data, 0}, {-1, 1024}}, {-1, 1024}},
    {start_send_calls_close, 1, {{-1, 33}}, {-1, 0}},
    {start_send_calls_sender, 0, {}, {-1, 1234}},
    {start_send_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {start_send_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {start_send_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {start_send_calls_open, 1, {{start_send_path, 0}}, {-1, 33}},
    {start_send_calls_size, 1, {{-1, 33}}, {-1, 0}},
    {start_send_calls_allocate, 2, {{-3, 0}, {-1, 0}}, {start_send_data, 0}},
    {start_send_calls_read, 3, {{-1, 33}, {start_send_data, 0}, {-1, 0}}, {-1, 0}},
    {start_send_calls_close, 1, {{-1, 33}}, {-1, 0}},
    {start_send_calls_sender, 0, {}, {-1, 1234}},
    {start_send_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {start_send_calls_target, 1, {{-1, 9}}, {-1, 9876}},
    {start_send_calls_message, 1, {{-3, 0}}, {-1, 0}},
    {start_send_calls_open, 1, {{start_send_path, 0}}, {-1, 33}},
    {start_send_calls_size, 1, {{-1, 33}}, {-1, 1024}},
    {start_send_calls_allocate, 2, {{-3, 0}, {-1, 1024}}, {start_send_data, 0}},
    {start_send_calls_read, 3, {{-1, 33}, {start_send_data, 0}, {-1, 1024}}, {-1, 7}},
    {start_send_calls_close, 1, {{-1, 33}}, {-1, 0}},
    {start_send_calls_sender, 0, {}, {-1, 1234}},
    {start_send_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
};
// End of reference cases npmshqhgnw.

// Reference cases, generated: set gphwkjhnrk, 6 cases. Do not edit by hand.
enum StepSlotsBuffer : int8_t {
    step_slots_first,
    step_slots_other,
    step_slots_last,
    step_slots_data
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepSlotsCase {
    uint32_t first_total{};
    uint32_t first_offset{};
    uint32_t first_peer{};
    StepSlotsRef first_content{};
    uint32_t other_total{};
    uint32_t other_offset{};
    uint32_t last_total{};
    uint32_t last_offset{};
    uint32_t last_peer{};
    StepSlotsRef last_content{};
    StepSlotsRef slot0{};
    StepSlotsRef slot5{};
    StepSlotsRef slot9{};
    /// Index into step_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepSlotsCase step_slots_cases[] = {
    {1u,
     1u,
     9876u,
     {step_slots_data, 0},
     1u,
     1u,
     1u,
     1u,
     9876u,
     {step_slots_data, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {4u,
     4u,
     9876u,
     {step_slots_data, 0},
     6u,
     6u,
     4u,
     4u,
     9876u,
     {step_slots_data, 0},
     {step_slots_first, 0},
     {step_slots_other, 0},
     {step_slots_last, 0},
     0,
     0,
     0,
     0},
    {4u,
     4u,
     9876u,
     {step_slots_data, 0},
     1u,
     1u,
     8u,
     1u,
     9876u,
     {step_slots_data, 0},
     {step_slots_first, 0},
     {-1, 0},
     {step_slots_last, 0},
     0,
     1,
     0,
     2},
    {9u,
     2u,
     9876u,
     {step_slots_data, 0},
     10u,
     3u,
     4u,
     2u,
     9876u,
     {step_slots_data, 0},
     {step_slots_first, 0},
     {step_slots_other, 0},
     {step_slots_last, 0},
     1,
     2,
     2,
     4},
    {1u,
     1u,
     9876u,
     {step_slots_data, 0},
     7u,
     2u,
     1u,
     1u,
     9876u,
     {step_slots_data, 0},
     {-1, 0},
     {step_slots_other, 0},
     {-1, 0},
     3,
     0,
     6,
     0},
    {3u,
     2u,
     9876u,
     {step_slots_data, 0},
     7u,
     2u,
     9u,
     2u,
     9876u,
     {step_slots_data, 0},
     {step_slots_first, 0},
     {step_slots_other, 0},
     {step_slots_last, 0},
     3,
     2,
     6,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepSlotsChange step_slots_changes[] = {
    {step_slots_last, 16, 0x08},
    {step_slots_first, 16, 0x09},
    {step_slots_last, 16, 0x04},
    {step_slots_first, 16, 0x03},
    {step_slots_last, 16, 0x09},
};

enum StepSlotsCalled : uint8_t { step_slots_calls_sender, step_slots_calls_directed };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepSlotsCall {
    StepSlotsCalled called{};
    uint8_t argument_count{};
    StepSlotsRef arguments[4]{};
    StepSlotsRef result{};
};

inline constexpr StepSlotsCall step_slots_calls[] = {
    {step_slots_calls_sender, 0, {}, {-1, 1234}},
    {step_slots_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {step_slots_calls_sender, 0, {}, {-1, 1234}},
    {step_slots_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {step_slots_calls_sender, 0, {}, {-1, 1234}},
    {step_slots_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {step_slots_calls_sender, 0, {}, {-1, 1234}},
    {step_slots_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
    {step_slots_calls_sender, 0, {}, {-1, 1234}},
    {step_slots_calls_directed, 4, {{-1, 1234}, {-1, 9876}, {-2, 0}, {-1, 522}}, {-1, 1}},
};
// End of reference cases gphwkjhnrk.

// Reference cases, generated: set rztrrnznjz, 2 cases. Do not edit by hand.
enum XmitInitBuffer : int8_t { xmit_init_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct XmitInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct XmitInitCase {
    XmitInitRef object_ptr{};
    uint32_t peer{};
    /// Index into xmit_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr XmitInitCase xmit_init_cases[] = {
    {{xmit_init_object, 0}, 9876u, 0, 2},
    {{xmit_init_object, 0}, 4294967295u, 2, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct XmitInitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr XmitInitChange xmit_init_changes[] = {
    {xmit_init_object, 4, 0x94},
    {xmit_init_object, 5, 0x26},
    {xmit_init_object, 4, 0xff},
    {xmit_init_object, 5, 0xff},
    {xmit_init_object, 6, 0xff},
    {xmit_init_object, 7, 0xff},
};
// End of reference cases rztrrnznjz.

// Reference cases, generated: set gvgrkrshpm, 6 cases. Do not edit by hand.
enum XmitSendBuffer : int8_t { xmit_send_object, xmit_send_packet, xmit_send_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct XmitSendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct XmitSendCase {
    XmitSendRef object_ptr{};
    XmitSendRef packet_ptr{};
    uint32_t object_peer{};
    uint8_t packet_type{};
    uint16_t packet_size{};
    uint8_t packet_subtype{};
    uint8_t game_first_status{};
    uint32_t game_first_id{};
    uint8_t game_last_status{};
    uint32_t game_last_id{};
    uint8_t game_spare_status{};
    uint32_t game_spare_id{};
    XmitSendRef root{};
    /// Index into xmit_send_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr XmitSendCase xmit_send_cases[] = {
    {{xmit_send_object, 0},
     {xmit_send_packet, 0},
     9876u,
     46u,
     8u,
     2u,
     1u,
     1234u,
     3u,
     9876u,
     1u,
     7654u,
     {xmit_send_game, 0},
     0,
     1},
    {{xmit_send_object, 0},
     {xmit_send_packet, 0},
     9876u,
     46u,
     260u,
     1u,
     1u,
     1234u,
     3u,
     9876u,
     1u,
     7654u,
     {xmit_send_game, 0},
     1,
     1},
    {{xmit_send_object, 0},
     {xmit_send_packet, 0},
     9876u,
     46u,
     522u,
     3u,
     1u,
     1234u,
     3u,
     9876u,
     1u,
     7654u,
     {xmit_send_game, 0},
     2,
     1},
    {{xmit_send_object, 0},
     {xmit_send_packet, 0},
     9876u,
     46u,
     4u,
     0u,
     1u,
     1234u,
     3u,
     9876u,
     1u,
     7654u,
     {xmit_send_game, 0},
     3,
     1},
    {{xmit_send_object, 0},
     {xmit_send_packet, 0},
     9876u,
     46u,
     8u,
     2u,
     2u,
     1234u,
     3u,
     9876u,
     1u,
     7654u,
     {xmit_send_game, 0},
     4,
     1},
    {{xmit_send_object, 0},
     {xmit_send_packet, 0},
     9876u,
     46u,
     8u,
     2u,
     2u,
     1234u,
     1u,
     9876u,
     1u,
     7654u,
     {xmit_send_game, 0},
     5,
     1},
};

enum XmitSendCalled : uint8_t { xmit_send_calls_directed };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct XmitSendCall {
    XmitSendCalled called{};
    uint8_t argument_count{};
    XmitSendRef arguments[4]{};
    XmitSendRef result{};
};

inline constexpr XmitSendCall xmit_send_calls[] = {
    {xmit_send_calls_directed,
     4,
     {{-1, 1234}, {-1, 9876}, {xmit_send_packet, 0}, {-1, 8}},
     {-1, 1}},
    {xmit_send_calls_directed,
     4,
     {{-1, 1234}, {-1, 9876}, {xmit_send_packet, 0}, {-1, 260}},
     {-1, 1}},
    {xmit_send_calls_directed,
     4,
     {{-1, 1234}, {-1, 9876}, {xmit_send_packet, 0}, {-1, 522}},
     {-1, 1}},
    {xmit_send_calls_directed,
     4,
     {{-1, 1234}, {-1, 9876}, {xmit_send_packet, 0}, {-1, 4}},
     {-1, 1}},
    {xmit_send_calls_directed,
     4,
     {{-1, 4294967295}, {-1, 9876}, {xmit_send_packet, 0}, {-1, 8}},
     {-1, 1}},
    {xmit_send_calls_directed,
     4,
     {{-1, 9876}, {-1, 9876}, {xmit_send_packet, 0}, {-1, 8}},
     {-1, 1}},
};
// End of reference cases gvgrkrshpm.

namespace file_checks {
using namespace oa::kingdoms;
namespace bytes = oa::base::bytes;
using Packet = std::vector<uint8_t>;

struct Sent {
    uint32_t sender{};
    uint32_t peer{};
    Packet bytes{};
};

/// Keeps a separate record of delivery and file activity for each match.
struct Match {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    RecordSession delivery{*game};
    TransferSession session{delivery, 1024};
    std::vector<Sent> sends{};
    std::string events{};
    std::string opened{}, created{}, directory{};
    Packet saved{};
    uint32_t handle{33};
    uint32_t size{7};
    uint32_t read_size{7};
    uint32_t output{44};

    Match() {
        game->players[1].status = 1;
        game->players[1].directplay_id = 1234;
        game->players[9].status = 3;
        game->players[9].index = 9;
        game->players[9].directplay_id = 9876;
        delivery.hooks.context = this;
        delivery.hooks.directed =
            [](void* context, uint32_t from, uint32_t to, std::span<const uint8_t> data) {
                auto& match = *static_cast<Match*>(context);
                match.sends.push_back({from, to, {data.begin(), data.end()}});
                match.events += 's';
                return 1u;
            };
        auto& files = session.files;
        files.context = this;
        files.open = [](void* context, const char* name) {
            auto& match = *static_cast<Match*>(context);
            match.events += 'o';
            match.opened = name;
            return match.handle;
        };
        files.size = [](void* context, oa_ref32 file) {
            auto& match = *static_cast<Match*>(context);
            OA_CHECK(file == match.handle);
            match.events += 'l';
            return match.size;
        };
        files.read = [](void* context, oa_ref32 file, std::span<uint8_t> data) {
            auto& match = *static_cast<Match*>(context);
            OA_CHECK(file == match.handle);
            OA_CHECK(data.size() == match.size);
            std::fill_n(data.begin(), std::min(match.read_size, match.size), uint8_t{0x79});
            match.events += 'r';
            return match.read_size;
        };
        files.directories = [](void* context, const char* name) {
            auto& match = *static_cast<Match*>(context);
            match.events += 'd';
            match.directory = name;
        };
        files.create = [](void* context, const char* name) {
            auto& match = *static_cast<Match*>(context);
            match.events += 'c';
            match.created = name;
            return match.output;
        };
        files.write = [](void* context, oa_ref32 file, std::span<const uint8_t> data) {
            auto& match = *static_cast<Match*>(context);
            OA_CHECK(file == match.output);
            match.events += 'w';
            match.saved.assign(data.begin(), data.end());
        };
        files.close = [](void* context, oa_ref32 file) {
            auto& match = *static_cast<Match*>(context);
            OA_CHECK(file == (match.created.empty() ? match.handle : match.output));
            match.events += 'x';
        };
    }
};

/// Compares the directed send, including its embedded length and destination.
template <class Call>
void check_sent(const Sent& sent, const Call& call) {
    OA_CHECK(call.argument_count == 4);
    OA_CHECK(sent.sender == call.arguments[0].offset);
    OA_CHECK(sent.peer == call.arguments[1].offset);
    OA_CHECK(sent.bytes.size() == static_cast<size_t>(call.arguments[3].offset));
}

/// Applies a case's changes to the expected packed record.
template <class State, class Input, class Changes>
State expected_state(State before, const Input& c, const Changes& changes, int buffer) {
    auto raw = std::bit_cast<std::array<uint8_t, sizeof(State)>>(before);
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count))
        if (change.buffer == buffer)
            raw.at(change.offset) = change.value;
    return std::bit_cast<State>(raw);
}

template <class T>
auto wire_bytes(const T& record) {
    return std::bit_cast<std::array<uint8_t, sizeof(T)>>(record);
}

/// Creates a block of known bytes with a distinctive start at the current position.
std::unique_ptr<FileTransfer> sending(uint32_t total, uint32_t offset, uint32_t peer) {
    auto file = std::make_unique<FileTransfer>();
    file->state = SendData{{TransferKind::sending, peer}, 1, total, offset};
    file->bytes = std::make_unique<uint8_t[]>(1030);
    std::fill_n(file->bytes.get(), 1030, uint8_t{0x79});
    return file;
}

/// Checks the wire prefix and payload separately from the policy for unused bytes.
void check_chunk(
    const Sent& sent, const std::array<uint8_t, 10>& header, std::span<const uint8_t> payload
) {
    const std::span packet(sent.bytes);
    OA_CHECK(packet.size() == 522);
    if (packet.size() != 522)
        return;
    OA_CHECK(std::ranges::equal(packet.first(10), header));
    OA_CHECK(std::ranges::equal(packet.subspan(10, payload.size()), payload));
    OA_CHECK(std::ranges::all_of(packet.subspan(10 + payload.size()), [](uint8_t byte) {
        return byte == 0;
    }));
}

void send_packets() {
    for (const auto& c : xmit_init_cases) {
        DataXmit link{TransferKind::receiving, 1};
        net_construct_data_xmit(link, c.peer);
        const auto expected = expected_state(DataXmit{}, c, xmit_init_changes, c.object_ptr.buffer);
        OA_CHECK(link.kind == TransferKind::base);
        OA_CHECK(link.peer == expected.peer);
    }
    for (const auto& c : xmit_send_cases) {
        Match match;
        auto* seats = match.game->players;
        seats[1].status = c.game_first_status;
        seats[1].directplay_id = c.game_first_id;
        seats[9].status = c.game_last_status;
        seats[9].directplay_id = c.game_last_id;
        seats[10].status = c.game_spare_status;
        seats[10].directplay_id = c.game_spare_id;
        FileChunk record{};
        record.header.type = c.packet_type;
        bytes::store_le16(record.header.length, c.packet_size);
        record.header.subtype = c.packet_subtype;
        const auto packet = wire_bytes(record);
        OA_CHECK(
            net_send_data_xmit_buffer(match.delivery, {TransferKind::base, c.object_peer}, packet)
        );
        OA_CHECK(match.sends.size() == 1);
        const auto& sent = match.sends.at(0);
        check_sent(sent, xmit_send_calls[c.first_call + c.call_count - 1]);
        OA_CHECK(sent.bytes == Packet(packet.begin(), packet.begin() + c.packet_size));
    }
    constexpr std::array<uint8_t, 10> headers[]{
        {46, 10, 2, 3, 1, 2, 0, 0, 0, 2},
        {46, 10, 2, 3, 0, 2, 0, 0, 0, 2},
        {46, 10, 2, 3, 7, 2, 0, 0, 7, 0},
        {46, 10, 2, 3, 0, 0, 0, 0, 0, 0},
        {46, 10, 2, 3, 4, 0, 0, 0, 1, 0},
        {46, 10, 2, 3, 255, 1, 0, 0, 255, 1}
    };
    size_t index = 0;
    for (const auto& c : chunk_sent_cases) {
        Match match;
        auto file = sending(c.object_total, c.object_offset, c.object_peer);
        std::memcpy(file->bytes.get() + c.object_offset, "QwErTyU", 7);
        auto& state = std::get<SendData>(file->state);
        const auto expected = expected_state(state, c, chunk_sent_changes, c.object_ptr.buffer);
        net_send_file_chunk(match.delivery, *file);
        OA_CHECK(wire_bytes(state) == wire_bytes(expected));
        OA_CHECK(match.sends.size() == 1);
        const auto& sent = match.sends.at(0);
        check_sent(sent, chunk_sent_calls[c.first_call + c.call_count - 1]);
        const auto& header = headers[index++];
        check_chunk(
            sent, header, {file->bytes.get() + c.object_offset, expected.offset - c.object_offset}
        );
    }
}

void start_sender() {
    constexpr std::array<uint8_t, 10> headers[]{
        {46, 10, 2, 3, 7, 0, 0, 0, 7, 0},
        {46, 10, 2, 3, 0, 4, 0, 0, 0, 2},
        {46, 10, 2, 3, 0, 0, 0, 0, 0, 0}
    };
    size_t index = 0;
    for (const auto& c : start_send_cases) {
        Match match;
        FileTransfer file;
        const auto* name = reinterpret_cast<const char*>(c.path_name);
        const auto calls = std::span(start_send_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls) {
            if (call.called == start_send_calls_size)
                match.size = static_cast<uint32_t>(call.result.offset);
            if (call.called == start_send_calls_read)
                match.read_size = static_cast<uint32_t>(call.result.offset);
        }
        const bool started = net_construct_send_data_for_request(match.session, file, name, c.slot);
        OA_CHECK(match.opened == name);
        const auto& state = std::get<SendData>(file.state);
        auto expected = expected_state(SendData{}, c, start_send_changes, c.object_ptr.buffer);
        OA_CHECK(state.link.kind == TransferKind::sending);
        OA_CHECK(state.link.peer == expected.link.peer);
        OA_CHECK(state.total == expected.total);
        if (match.read_size != match.size) {
            // A short read must close the file without sending the unread tail.
            OA_CHECK(!started);
            OA_CHECK(match.events == "olrx");
            OA_CHECK(match.sends.empty());
            OA_CHECK(!file.bytes && !state.content && !state.offset);
            continue;
        }
        OA_CHECK(started);
        OA_CHECK(state.offset == expected.offset);
        OA_CHECK(state.content == 1 && expected.content != 0 && file.bytes);
        std::string order;
        for (const auto& call : calls) {
            switch (call.called) {
            case start_send_calls_target:
                OA_CHECK(state.link.peer == call.result.offset);
                break;
            case start_send_calls_open:
                order += 'o';
                OA_CHECK(match.handle == call.result.offset);
                break;
            case start_send_calls_size:
                order += 'l';
                OA_CHECK(state.total == call.result.offset);
                break;
            case start_send_calls_read:
                order += 'r';
                OA_CHECK(state.total == call.arguments[2].offset);
                break;
            case start_send_calls_close:
                order += 'x';
                break;
            case start_send_calls_directed:
                order += 's';
                check_sent(match.sends.at(0), call);
                break;
            default:
                break;
            }
        }
        OA_CHECK(match.events == order);
        const Packet payload(expected.offset, uint8_t{0x79});
        check_chunk(match.sends.at(0), headers[index++], payload);
    }
    for (const auto& c : end_send_cases) {
        auto file = sending(7, 7, 9876);
        auto& state = std::get<SendData>(file->state);
        if (c.object_content.buffer < 0) {
            file->bytes.reset();
            state.content = 0;
        }
        OA_CHECK(c.call_count == static_cast<uint32_t>(file->bytes != nullptr));
        if (c.call_count)
            OA_CHECK(end_send_calls[c.first_call].arguments[0].buffer == c.object_content.buffer);
        net_destroy_send_data(*file);
        OA_CHECK(!file->bytes);
        OA_CHECK(state.link.kind == TransferKind::base);
    }
    for (const auto& c : bad_subtype_cases) {
        const auto& call = bad_subtype_calls[c.first_call];
        const auto status = net_log_bad_file_subtype({46, {}, c.packet_subtype});
        OA_CHECK(
            status ==
            (call.argument_count == 1 ? TransferResult::duplicate : TransferResult::unexpected)
        );
        if (call.argument_count == 2)
            OA_CHECK(call.arguments[1].offset == c.packet_subtype);
    }
}

template <class Input>
KingdomsPlayer remote(const Input& c) {
    KingdomsPlayer seat{};
    seat.status = c.seat_status;
    seat.index = c.seat_index;
    seat.directplay_id = c.seat_id;
    return seat;
}

void check_request(const Sent& sent) {
    const Packet request{46, 4, 1, 1, 109, 97, 112, 115, 92, 97, 46, 116, 110, 116, 0};
    OA_CHECK(sent.bytes.size() == 260);
    OA_CHECK(std::equal(request.begin(), request.end(), sent.bytes.begin()));
}

void start_receiver() {
    for (const auto& c : start_recv_cases) {
        Match match;
        FileTransfer file;
        const auto* name = reinterpret_cast<const char*>(c.path_name);
        OA_CHECK(net_construct_recv_data_request(match.delivery, file, name, remote(c)));
        const auto& state = std::get<RecvData>(file.state);
        RecvData before{};
        before.link.kind = TransferKind::receiving;
        const auto expected = expected_state(before, c, start_recv_changes, c.object_ptr.buffer);
        OA_CHECK(wire_bytes(state) == wire_bytes(expected));
        OA_CHECK(match.events == "s");
        check_sent(match.sends.at(0), start_recv_calls[c.first_call + c.call_count - 1]);
        check_request(match.sends.at(0));
    }
    for (const auto& c : request_slot_cases) {
        Match match;
        const auto* name = reinterpret_cast<const char*>(c.path_name);
        OA_CHECK(net_alloc_file_request_slot(match.session, name, remote(c)));
        OA_CHECK(match.session.slots[9]);
        const auto& state = std::get<RecvData>(match.session.slots[9]->state);
        OA_CHECK(state.link.peer == 9876);
        OA_CHECK(std::string_view(state.name) == name);
        OA_CHECK(match.events == "s");
        check_sent(match.sends.at(0), request_slot_calls[c.first_call + c.call_count - 1]);
        check_request(match.sends.at(0));
    }
    for (const auto& c : end_recv_cases) {
        FileTransfer file;
        auto& state = file.state.emplace<RecvData>();
        state.link.kind = TransferKind::receiving;
        if (c.object_content.buffer >= 0) {
            file.bytes = std::make_unique<uint8_t[]>(4);
            state.content = 1;
        }
        OA_CHECK(end_recv_calls[c.first_call].arguments[0].buffer == c.object_content.buffer);
        net_destroy_recv_data(file);
        OA_CHECK(!file.bytes);
        OA_CHECK(state.link.kind == TransferKind::base);
    }
}

void receive_packets() {
    constexpr TransferResult results[]{
        TransferResult::ok,
        TransferResult::ok,
        TransferResult::ok,
        TransferResult::malformed,
        TransferResult::ok,
        TransferResult::unexpected,
        TransferResult::rejected,
        TransferResult::ok,
        TransferResult::malformed,
        TransferResult::ok
    };
    size_t index = 0;
    for (const auto& c : chunk_received_cases) {
        Match match;
        FileTransfer file;
        auto& state = file.state.emplace<RecvData>();
        state.link.kind = TransferKind::receiving;
        state.total = c.object_total;
        state.offset = c.object_offset;
        std::memcpy(state.name, c.object_name, sizeof(c.object_name));
        if (c.object_content.buffer >= 0) {
            file.bytes = std::make_unique<uint8_t[]>(1024);
            state.content = 1;
        }
        FileChunk packet{};
        packet.header = {46, {10, 2}, c.packet_subtype};
        bytes::store_le32(packet.total, c.packet_total);
        bytes::store_le16(packet.count, c.packet_count);
        std::copy_n(c.packet_text, 8, packet.data);
        auto expected = expected_state(state, c, chunk_received_changes, c.object_ptr.buffer);
        const std::array<uint8_t, 1024> empty{};
        const auto data = expected_state(empty, c, chunk_received_changes, chunk_received_data);
        const auto result = net_receive_file_chunk(match.session, file, wire_bytes(packet));
        OA_CHECK(result == results[index++]);
        std::string order;
        for (const auto& call :
             std::span(chunk_received_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case chunk_received_calls_allocate:
                OA_CHECK(state.total == call.arguments[0].offset);
                OA_CHECK(expected.content != 0);
                expected.content = 1;
                break;
            case chunk_received_calls_mkdir:
                order += 'd';
                OA_CHECK(match.directory == "maps\\");
                break;
            case chunk_received_calls_output:
                order += 'c';
                OA_CHECK(match.created == "maps\\a.tnt");
                break;
            case chunk_received_calls_write:
                order += 'w';
                OA_CHECK(match.saved.size() == static_cast<size_t>(call.arguments[2].offset));
                OA_CHECK(std::equal(match.saved.begin(), match.saved.end(), data.begin()));
                break;
            case chunk_received_calls_close:
                order += 'x';
                break;
            case chunk_received_calls_stop:
                OA_CHECK(result == TransferResult::rejected);
                break;
            default:
                break;
            }
        }
        OA_CHECK(match.events == order);
        OA_CHECK(wire_bytes(state) == wire_bytes(expected));
        OA_CHECK((file.bytes != nullptr) == (expected.content != 0));
        if (file.bytes && state.offset <= data.size())
            OA_CHECK(std::equal(data.begin(), data.begin() + state.offset, file.bytes.get()));
    }
}

template <class Case>
void populate(TransferSlots& slots, const Case& c) {
    if (c.slot0.buffer >= 0)
        slots[0] = sending(c.first_total, c.first_offset, c.first_peer);
    if (c.slot5.buffer >= 0) {
        slots[5] = std::make_unique<FileTransfer>();
        auto& receiver = slots[5]->state.emplace<RecvData>();
        receiver.link.kind = TransferKind::receiving;
        receiver.total = c.other_total;
        receiver.offset = c.other_offset;
    }
    if (c.slot9.buffer >= 0)
        slots[9] = sending(c.last_total, c.last_offset, c.last_peer);
}

void service_slots() {
    for (const auto& c : clear_slots_cases) {
        TransferSlots slots{};
        for (auto& slot : slots)
            slot = sending(5, 2, 123);
        net_clear_file_transfer_slots(slots);
        OA_CHECK(slots.size() == 10);
        const uint32_t after[]{
            c.slot0_after,
            c.slot1_after,
            c.slot2_after,
            c.slot3_after,
            c.slot4_after,
            c.slot5_after,
            c.slot6_after,
            c.slot7_after,
            c.slot8_after,
            c.slot9_after
        };
        for (size_t i = 0; i < slots.size(); ++i)
            OA_CHECK(static_cast<bool>(slots[i]) == (after[i] != 0));
        OA_CHECK(c.slot9_written && !c.slot10_written);
    }
    for (const auto& c : drop_slots_cases) {
        TransferSlots slots{};
        populate(slots, c);
        // The call log describes the fixture in seat order. The owning pointers
        // expose which seats were released, but no relative destruction times.
        const auto calls = std::span(drop_slots_calls).subspan(c.first_call, c.call_count);
        const int buffers[]{c.slot0.buffer, c.slot5.buffer, c.slot9.buffer};
        const size_t seats[]{0, 5, 9};
        std::array<bool, 10> occupied{};
        size_t next = 0;
        for (size_t i = 0; i < 3; ++i) {
            const auto& slot = slots[seats[i]];
            occupied[seats[i]] = static_cast<bool>(slot);
            if (slot) {
                OA_CHECK(next < calls.size());
                if (next >= calls.size())
                    break;
                const auto& call = calls[next++];
                OA_CHECK(call.arguments[0].buffer == buffers[i]);
                OA_CHECK(
                    call.called == (std::holds_alternative<SendData>(slot->state)
                                        ? drop_slots_calls_drop_send
                                        : drop_slots_calls_drop_recv)
                );
                OA_CHECK(call.arguments[1].offset == 1);
            }
        }
        OA_CHECK(next == calls.size());
        net_destroy_file_transfer_slots(slots);
        size_t released = 0;
        for (size_t seat = 0; seat < slots.size(); ++seat) {
            if (occupied[seat] && !slots[seat])
                ++released;
            OA_CHECK(!slots[seat]);
        }
        OA_CHECK(released == calls.size());
    }
    for (const auto& c : slot_pending_cases) {
        TransferSlots slots{};
        populate(slots, c);
        OA_CHECK(net_any_file_slot_pending(slots) == c.result);
    }
    for (const auto& c : slot_progress_cases) {
        TransferSlots slots{};
        populate(slots, c);
        OA_CHECK(net_lowest_file_slot_progress(slots) == c.result);
    }
    const Packet payloads[]{
        {121, 121, 121, 121, 121, 121, 121},
        {121, 121, 121, 121, 121, 121, 121},
        {121, 121},
        {121},
        {121, 121, 121, 121, 121, 121, 121}
    };
    constexpr std::array<uint8_t, 10> headers[]{
        {46, 10, 2, 3, 8, 0, 0, 0, 7, 0},
        {46, 10, 2, 3, 9, 0, 0, 0, 7, 0},
        {46, 10, 2, 3, 4, 0, 0, 0, 2, 0},
        {46, 10, 2, 3, 3, 0, 0, 0, 1, 0},
        {46, 10, 2, 3, 9, 0, 0, 0, 7, 0}
    };
    size_t index = 0;
    for (const auto& c : step_slots_cases) {
        Match match;
        auto& slots = match.session.slots;
        populate(slots, c);
        net_service_pending_file_slots(match.session);
        size_t i = 0;
        for (const auto& call : std::span(step_slots_calls).subspan(c.first_call, c.call_count)) {
            if (call.called != step_slots_calls_directed)
                continue;
            const auto& sent = match.sends.at(i++);
            check_sent(sent, call);
            check_chunk(sent, headers[index], payloads[index]);
            ++index;
        }
        OA_CHECK(match.sends.size() == i);
        const auto check_sender = [&](size_t slot, int buffer, uint32_t before) {
            if (!slots[slot])
                return;
            SendData start{};
            start.offset = before;
            const auto expected = expected_state(start, c, step_slots_changes, buffer);
            OA_CHECK(std::get<SendData>(slots[slot]->state).offset == expected.offset);
        };
        check_sender(0, step_slots_first, c.first_offset);
        check_sender(9, step_slots_last, c.last_offset);
        if (slots[5])
            OA_CHECK(std::get<RecvData>(slots[5]->state).offset == c.other_offset);
    }
}

/// Empty files finish immediately and have no bytes left for the loading loop.
void empty_files() {
    Match match;
    auto& slots = match.session.slots;
    slots[0] = sending(0, 0, 9876);
    OA_CHECK(net_lowest_file_slot_progress(slots) == 100);
    OA_CHECK(net_any_file_slot_pending(slots) == 0);
    net_service_pending_file_slots(match.session);
    OA_CHECK(match.sends.empty());
    slots[0].reset();
    OA_CHECK(net_alloc_file_request_slot(match.session, "empty", match.game->players[9]));
    FileChunk chunk{};
    chunk.header = {46, {10, 2}, 3};
    OA_CHECK(net_handle_file_transfer(match.session, wire_bytes(chunk), 9) == TransferResult::ok);
    OA_CHECK(match.created == "empty" && match.saved.empty());
    OA_CHECK(net_lowest_file_slot_progress(slots) == 100);
    OA_CHECK(net_any_file_slot_pending(slots) == 0);
}

void dispatch() {
    constexpr uint8_t reasons[]{1, 1, 1, 0, 0};
    size_t rejected = 0;
    for (const auto& c : dispatch_file_cases) {
        Match match;
        FileRequest request{};
        request.header.type = c.packet_type;
        request.header.subtype = c.packet_subtype;
        bytes::store_le16(request.header.length, c.packet_size);
        std::memcpy(request.name, c.packet_path, sizeof(c.packet_path));
        if (c.slot9.buffer >= 0)
            match.session.slots[9] = sending(7, 2, 9876);
        const auto calls = std::span(dispatch_file_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == dispatch_file_calls_open)
                match.handle = static_cast<uint32_t>(call.result.offset);
        const auto result = net_handle_file_transfer(match.session, wire_bytes(request), c.slot);
        std::string order;
        for (const auto& call : calls) {
            switch (call.called) {
            case dispatch_file_calls_open:
                order += 'o';
                OA_CHECK(match.opened == request.name);
                break;
            case dispatch_file_calls_close:
                order += 'x';
                break;
            case dispatch_file_calls_directed: {
                order += 's';
                OA_CHECK(result == TransferResult::ok);
                const auto& sent = match.sends.at(0);
                check_sent(sent, call);
                const Packet expected{46, 8, 0, 2, reasons[rejected++], 0, 0, 0};
                OA_CHECK(sent.bytes == expected);
                break;
            }
            case dispatch_file_calls_construct:
                order += "olrxs";
                OA_CHECK(result == TransferResult::ok);
                OA_CHECK(match.session.slots.at(static_cast<size_t>(call.arguments[2].offset)));
                OA_CHECK(std::get<SendData>(match.session.slots[9]->state).offset == 7);
                break;
            case dispatch_file_calls_existing:
                OA_CHECK(
                    result ==
                    (c.packet_subtype == 1 ? TransferResult::duplicate : TransferResult::unexpected)
                );
                OA_CHECK(std::get<SendData>(match.session.slots[9]->state).offset == 2);
                break;
            default:
                break;
            }
        }
        if (calls.size() == 1 && calls.front().called == dispatch_file_calls_message)
            OA_CHECK(result == TransferResult::unexpected);
        OA_CHECK(match.events == order);
    }
}

void invalid_records() {
    Match match;
    auto& session = match.session;
    auto& seat = match.game->players[9];
    FileRequest request{};
    request.header = {46, {4, 1}, 1};
    std::fill_n(request.name, 256, 'x');
    auto packet = wire_bytes(request);
    OA_CHECK(net_handle_file_transfer(session, packet, 10) == TransferResult::malformed);
    OA_CHECK(net_handle_file_transfer(session, packet, 9) == TransferResult::malformed);
    for (size_t length = 0; length < packet.size(); ++length)
        OA_CHECK(
            net_handle_file_transfer(session, std::span(packet).first(length), 9) ==
            TransferResult::malformed
        );
    for (const auto length : {0, 1, 2, 3, 4, 261}) {
        bytes::store_le16(request.header.length, static_cast<uint16_t>(length));
        OA_CHECK(
            net_handle_file_transfer(session, wire_bytes(request), 9) == TransferResult::malformed
        );
    }
    request.header = {45, {4, 1}, 1};
    request.name[3] = 0;
    OA_CHECK(
        net_handle_file_transfer(session, wire_bytes(request), 9) == TransferResult::malformed
    );
    OA_CHECK(!net_alloc_file_request_slot(session, std::string(256, 'x'), seat));
    OA_CHECK(!net_alloc_file_request_slot(session, std::string_view("x\0y", 3), seat));
    OA_CHECK(match.events.empty());
    OA_CHECK(net_alloc_file_request_slot(session, std::string(255, 'x'), seat));
    OA_CHECK(match.sends.at(0).bytes.back() == 0);
    FileChunk chunk{};
    chunk.header = {46, {10, 2}, 3};
    bytes::store_le32(chunk.total, 1025);
    OA_CHECK(
        net_handle_file_transfer(session, wire_bytes(chunk), 9) == TransferResult::unavailable
    );
    bytes::store_le32(chunk.total, 1024);
    bytes::store_le16(chunk.count, 513);
    OA_CHECK(net_handle_file_transfer(session, wire_bytes(chunk), 9) == TransferResult::malformed);
    bytes::store_le16(chunk.count, 512);
    bytes::store_le16(chunk.header.length, 9);
    OA_CHECK(net_handle_file_transfer(session, wire_bytes(chunk), 9) == TransferResult::malformed);
    FileRefusal refusal{{46, {8, 0}, 2}, {}};
    OA_CHECK(net_handle_file_transfer(session, wire_bytes(refusal), 9) == TransferResult::rejected);
    refusal.header.length[0] = 7;
    OA_CHECK(
        net_handle_file_transfer(session, wire_bytes(refusal), 9) == TransferResult::malformed
    );
    net_destroy_file_transfer_slots(session.slots);
    seat.index = 10;
    OA_CHECK(!net_alloc_file_request_slot(session, "x", seat));
    FileTransfer file;
    match.handle = 0;
    OA_CHECK(!net_construct_send_data_for_request(session, file, "x", 9));
    match.handle = 33;
    match.size = 1025;
    OA_CHECK(!net_construct_send_data_for_request(session, file, "x", 9));
}
} // namespace file_checks

void test_files() {
    file_checks::send_packets();
    file_checks::start_sender();
    file_checks::start_receiver();
    file_checks::receive_packets();
    file_checks::service_slots();
    file_checks::empty_files();
    file_checks::dispatch();
    file_checks::invalid_records();
}

} // namespace

int main() {
    test_traffic();
    test_seats();
    test_files();
    return oa::test::check_exit_status();
}
