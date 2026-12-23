// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A campaign book, a definition file, and the string lists on the book screen.

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/tdf.hpp"
#include "oa/kingdoms/data/tdf/asset_open.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include "oa/test/check.hpp"
#include "oa/test/damaged_archive.hpp"
#include "oa/test/scratch_directory.hpp"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace reader = oa::kingdoms::data::tdf::reader;
namespace lists = oa::kingdoms::data::tdf::lists;
namespace formats = oa::formats::tdf;

constexpr int kLogCap = 32;

void* g_freed[kLogCap];
int g_freed_count = 0;

void clear_freed() {
    g_freed_count = 0;
}

bool freed_at(int index, void* pointer) {
    return index < g_freed_count && g_freed[index] == pointer;
}

bool was_freed(void* pointer) {
    for (int i = 0; i < g_freed_count; ++i) {
        if (g_freed[i] == pointer) {
            return true;
        }
    }
    return false;
}

struct OwnedText {
    uint8_t* block = nullptr;
    char* text = nullptr;
};

OwnedText make_text(const char* letters, uint8_t share) {
    const std::size_t length = std::strlen(letters);
    auto* block = static_cast<uint8_t*>(::operator new(length + 2));
    block[0] = share;
    std::memcpy(block + 1, letters, length + 1);
    OwnedText owned;
    owned.block = block;
    owned.text = reinterpret_cast<char*>(block + 1);
    return owned;
}

uint8_t share_of(const char* text) {
    return *(reinterpret_cast<const uint8_t*>(text) - 1);
}

void set_text(lists::CountedString& text, OwnedText owned, uint32_t length) {
    text.lead = 0x5a;
    text.gap[0] = 0x5a;
    text.gap[1] = 0x5a;
    text.gap[2] = 0x5a;
    text.text = owned.text;
    text.length = length;
    text.capacity = 8;
}

bool lead_kept(const lists::CountedString& text) {
    return text.lead == 0x5a && text.gap[0] == 0x5a && text.gap[1] == 0x5a && text.gap[2] == 0x5a;
}

void check_list_is_empty() {
    OA_CHECK(reader::not_implemented_routines().empty());
}

void check_checksum_body() {
    const uint8_t one[] = {0x41, 0xff};
    OA_CHECK(formats::buffer_hash(one, 1) == 0x41414141u);
    OA_CHECK(formats::buffer_hash(one, 0) == 0u);
    OA_CHECK(formats::buffer_hash(nullptr, -1) == 0u);

    const uint8_t pair[] = {0x01, 0x02};
    OA_CHECK(formats::buffer_hash(pair, 2) == 0x02040303u);

    uint8_t ones[300];
    std::memset(ones, 0x01, sizeof ones);
    OA_CHECK(formats::buffer_hash(ones, 300) == 0x2c32002cu);

    const uint8_t five[] = {0x01, 0x00, 0x00, 0x00, 0xff};
    OA_CHECK(formats::buffer_hash(five, 5) == 0x0202fe00u);
}

void check_checksum_dwords() {
    reader::BodyFolds folds{};
    const uint8_t kept[] = {0x41, 0xff};
    reader::checksum_body_and_dwords(folds, kept, 0);
    OA_CHECK(folds.byte_length == 0u);
    OA_CHECK(folds.byte_folds == 0u);
    OA_CHECK(folds.dword_sum == 0u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 0u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    reader::checksum_body_and_dwords(folds, nullptr, -1);
    OA_CHECK(folds.byte_length == 0xffffffffu);
    OA_CHECK(folds.byte_folds == 0u);
    OA_CHECK(folds.dword_sum == 0u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 0u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    reader::checksum_body_and_dwords(folds, kept, 1);
    OA_CHECK(folds.byte_length == 1u);
    OA_CHECK(folds.byte_folds == 0x41414141u);
    OA_CHECK(folds.dword_sum == 0u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 0u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    const uint8_t word[] = {0x01, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff};
    reader::checksum_body_and_dwords(folds, word, 4);
    OA_CHECK(folds.byte_length == 4u);
    OA_CHECK(folds.byte_folds == 0x01070101u);
    OA_CHECK(folds.dword_sum == 1u);
    OA_CHECK(folds.dword_xor == 1u);
    OA_CHECK(folds.dword_index_xor_sum == 1u);
    OA_CHECK(folds.dword_index_add_xor == 1u);

    reader::checksum_body_and_dwords(folds, word, 5);
    OA_CHECK(folds.byte_length == 5u);
    OA_CHECK(folds.byte_folds == 0x0202fe00u);
    OA_CHECK(folds.dword_sum == 1u);
    OA_CHECK(folds.dword_xor == 1u);
    OA_CHECK(folds.dword_index_xor_sum == 1u);
    OA_CHECK(folds.dword_index_add_xor == 1u);

    const uint8_t two[] = {0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
    reader::checksum_body_and_dwords(folds, two, 8);
    OA_CHECK(folds.byte_length == 8u);
    OA_CHECK(folds.byte_folds == 0x001e0002u);
    OA_CHECK(folds.dword_sum == 2u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 1u);
    OA_CHECK(folds.dword_index_add_xor == 3u);

    uint8_t many[257 * 4] = {};
    many[0] = 1;
    reader::checksum_body_and_dwords(folds, many, 257 * 4);
    OA_CHECK(folds.byte_length == 1028u);
    OA_CHECK(folds.byte_folds == 0x01070101u);
    OA_CHECK(folds.dword_sum == 1u);
    OA_CHECK(folds.dword_xor == 1u);
    OA_CHECK(folds.dword_index_xor_sum == 0x8081u);
    OA_CHECK(folds.dword_index_add_xor == 0x101u);
}

// Cases recorded from the program for checksum_body_and_dwords.
// Reference cases, generated: set gstysvqphz, 16 cases. Do not edit by hand.
enum ChecksumBodyAndDwordsBuffer : int8_t {
    checksum_body_and_dwords_folds,
    checksum_body_and_dwords_body
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChecksumBodyAndDwordsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChecksumBodyAndDwordsCase {
    const char* name{};
    ChecksumBodyAndDwordsRef out{};
    ChecksumBodyAndDwordsRef bytes{};
    int32_t length{};
    uint8_t body_data[64]{};
    /// Index into checksum_body_and_dwords_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ChecksumBodyAndDwordsCase checksum_body_and_dwords_cases[] = {
    {"case 0 length 0",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     0,
     {12u,  60u,  58u, 17u,  208u, 94u,  33u,  87u,  54u,  95u, 15u,  31u,  110u, 102u, 56u,  160u,
      231u, 110u, 95u, 150u, 27u,  155u, 193u, 106u, 172u, 88u, 88u,  102u, 206u, 63u,  134u, 72u,
      184u, 179u, 29u, 105u, 173u, 89u,  185u, 46u,  93u,  3u,  166u, 186u, 135u, 134u, 204u, 117u,
      154u, 122u, 46u, 181u, 133u, 130u, 130u, 204u, 211u, 89u, 242u, 56u,  237u, 219u, 123u, 22u},
     0,
     24},
    {"case 1 length 1",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     1,
     {150u, 154u, 197u, 80u,  82u,  141u, 233u, 207u, 226u, 139u, 155u, 131u, 186u,
      192u, 222u, 62u,  174u, 178u, 133u, 218u, 82u,  86u,  124u, 97u,  12u,  93u,
      126u, 127u, 109u, 246u, 117u, 96u,  102u, 81u,  216u, 245u, 169u, 141u, 129u,
      96u,  234u, 16u,  248u, 11u,  214u, 55u,  58u,  7u,   250u, 35u,  69u,  176u,
      181u, 180u, 76u,  33u,  230u, 160u, 160u, 251u, 195u, 24u,  95u,  220u},
     24,
     24},
    {"case 2 length 4",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     4,
     {202u, 84u,  112u, 52u,  122u, 68u,  188u, 218u, 46u,  156u, 7u,  183u, 38u,  45u,  72u,  35u,
      64u,  141u, 88u,  135u, 211u, 177u, 22u,  88u,  230u, 131u, 32u, 105u, 48u,  209u, 187u, 247u,
      174u, 246u, 104u, 4u,   24u,  32u,  159u, 104u, 186u, 155u, 71u, 217u, 232u, 141u, 42u,  140u,
      233u, 230u, 66u,  187u, 113u, 53u,  172u, 32u,  104u, 215u, 63u, 104u, 140u, 51u,  141u, 33u},
     48,
     24},
    {"case 3 length 8",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     8,
     {1u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     72,
     24},
    {"case 4 length 11",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     11,
     {196u, 83u, 227u, 201u, 12u,  188u, 230u, 134u, 246u, 37u,  27u,  55u,  27u,  84u, 122u, 18u,
      90u,  10u, 219u, 237u, 205u, 46u,  15u,  229u, 216u, 102u, 161u, 144u, 43u,  62u, 159u, 154u,
      203u, 85u, 141u, 151u, 252u, 117u, 3u,   114u, 122u, 34u,  21u,  102u, 253u, 39u, 188u, 198u,
      230u, 74u, 187u, 231u, 113u, 56u,  187u, 146u, 27u,  148u, 233u, 166u, 191u, 80u, 2u,   124u},
     96,
     23},
    {"case 5 length 64",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     64,
     {183u, 78u,  94u,  208u, 191u, 5u,   132u, 54u,  180u, 75u, 45u,  66u,  41u,
      238u, 39u,  200u, 163u, 62u,  192u, 139u, 173u, 73u,  71u, 57u,  122u, 15u,
      218u, 27u,  33u,  196u, 159u, 208u, 71u,  232u, 84u,  68u, 252u, 62u,  32u,
      93u,  212u, 171u, 62u,  229u, 203u, 254u, 27u,  185u, 98u, 149u, 250u, 199u,
      62u,  173u, 69u,  100u, 137u, 95u,  37u,  1u,   148u, 89u, 191u, 42u},
     119,
     24},
    {"case 6 length 12",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     12,
     {106u, 105u, 177u, 167u, 245u, 171u, 111u, 14u,  217u, 20u,  110u, 87u,  130u,
      233u, 167u, 126u, 254u, 162u, 136u, 102u, 113u, 3u,   107u, 39u,  217u, 36u,
      184u, 4u,   90u,  142u, 12u,  152u, 88u,  59u,  10u,  129u, 235u, 239u, 44u,
      240u, 90u,  161u, 17u,  115u, 182u, 76u,  165u, 151u, 179u, 11u,  184u, 37u,
      216u, 91u,  116u, 226u, 239u, 85u,  54u,  109u, 208u, 89u,  230u, 139u},
     143,
     24},
    {"case 7 length 40",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     40,
     {10u,  141u, 101u, 57u,  233u, 109u, 92u,  86u,  113u, 206u, 3u,   213u, 143u,
      37u,  119u, 104u, 239u, 143u, 213u, 174u, 182u, 18u,  220u, 70u,  253u, 129u,
      250u, 254u, 218u, 105u, 204u, 73u,  59u,  255u, 8u,   109u, 193u, 188u, 49u,
      56u,  35u,  173u, 238u, 122u, 186u, 14u,  235u, 174u, 185u, 88u,  166u, 147u,
      198u, 57u,  50u,  14u,  200u, 202u, 42u,  34u,  109u, 99u,  99u,  252u},
     167,
     24},
    {"case 8 length 44",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     44,
     {39u,  220u, 38u,  197u, 155u, 105u, 230u, 84u,  161u, 37u,  46u,  95u, 101u, 242u, 183u, 176u,
      168u, 241u, 152u, 6u,   70u,  77u,  156u, 94u,  142u, 201u, 205u, 71u, 230u, 173u, 152u, 119u,
      217u, 184u, 30u,  90u,  231u, 30u,  125u, 155u, 3u,   133u, 127u, 17u, 216u, 132u, 245u, 98u,
      45u,  163u, 126u, 8u,   167u, 128u, 29u,  131u, 56u,  114u, 199u, 56u, 63u,  241u, 169u, 36u},
     191,
     24},
    {"case 9 length 10",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     10,
     {119u, 148u, 87u,  197u, 74u,  227u, 37u,  193u, 33u,  37u,  75u,  127u, 53u,
      128u, 65u,  228u, 121u, 252u, 138u, 14u,  184u, 47u,  219u, 202u, 199u, 81u,
      195u, 173u, 76u,  126u, 119u, 182u, 161u, 187u, 206u, 53u,  208u, 149u, 177u,
      153u, 168u, 8u,   111u, 36u,  99u,  148u, 186u, 99u,  230u, 35u,  190u, 246u,
      115u, 142u, 243u, 121u, 138u, 45u,  59u,  155u, 185u, 32u,  194u, 168u},
     215,
     24},
    {"case 10 length 5",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     5,
     {155u, 74u,  103u, 139u, 180u, 193u, 204u, 217u, 119u, 60u,  22u,  108u, 146u,
      156u, 139u, 81u,  20u,  175u, 200u, 183u, 216u, 249u, 34u,  84u,  210u, 152u,
      77u,  35u,  31u,  112u, 27u,  216u, 99u,  193u, 229u, 232u, 198u, 30u,  7u,
      73u,  29u,  44u,  254u, 165u, 39u,  225u, 71u,  51u,  132u, 154u, 218u, 124u,
      121u, 162u, 17u,  238u, 239u, 77u,  227u, 22u,  206u, 79u,  91u,  215u},
     239,
     24},
    {"case 11 length 31",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     31,
     {91u,  21u,  145u, 43u,  18u,  99u,  213u, 129u, 67u,  187u, 86u,  224u, 96u,
      126u, 116u, 229u, 6u,   205u, 43u,  155u, 106u, 214u, 219u, 80u,  173u, 171u,
      217u, 148u, 211u, 144u, 93u,  235u, 69u,  105u, 180u, 171u, 155u, 2u,   2u,
      226u, 125u, 71u,  44u,  247u, 201u, 233u, 14u,  199u, 89u,  89u,  196u, 65u,
      10u,  49u,  153u, 253u, 148u, 48u,  202u, 36u,  153u, 242u, 35u,  247u},
     263,
     24},
    {"case 12 length 22",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     22,
     {165u, 200u, 53u,  138u, 84u,  79u,  189u, 119u, 117u, 92u,  209u, 84u,  60u,
      117u, 100u, 225u, 247u, 212u, 116u, 243u, 54u,  217u, 152u, 60u,  211u, 159u,
      23u,  245u, 194u, 253u, 133u, 242u, 81u,  156u, 226u, 157u, 58u,  145u, 167u,
      188u, 220u, 178u, 245u, 160u, 76u,  60u,  149u, 45u,  70u,  240u, 182u, 19u,
      108u, 35u,  6u,   212u, 243u, 162u, 230u, 250u, 47u,  39u,  226u, 205u},
     287,
     24},
    {"case 13 length 11",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     11,
     {72u,  129u, 11u,  51u,  200u, 161u, 93u,  151u, 211u, 87u,  142u, 180u, 179u,
      114u, 156u, 192u, 166u, 5u,   90u,  214u, 0u,   236u, 202u, 62u,  28u,  189u,
      11u,  199u, 155u, 193u, 8u,   134u, 96u,  227u, 42u,  115u, 253u, 239u, 148u,
      212u, 30u,  122u, 137u, 44u,  133u, 247u, 165u, 175u, 125u, 173u, 42u,  182u,
      123u, 95u,  191u, 24u,  40u,  185u, 73u,  216u, 51u,  86u,  24u,  114u},
     311,
     24},
    {"case 14 length 39",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     39,
     {162u, 168u, 159u, 160u, 210u, 35u,  158u, 44u,  28u,  53u,  186u, 238u, 17u,
      105u, 152u, 104u, 145u, 91u,  229u, 120u, 98u,  30u,  224u, 81u,  225u, 177u,
      81u,  198u, 247u, 47u,  128u, 189u, 132u, 144u, 235u, 24u,  248u, 163u, 17u,
      167u, 84u,  2u,   105u, 187u, 84u,  78u,  230u, 8u,   5u,   23u,  48u,  254u,
      239u, 13u,  180u, 179u, 32u,  112u, 205u, 12u,  40u,  17u,  133u, 108u},
     335,
     24},
    {"case 15 length 8",
     {checksum_body_and_dwords_folds, 0},
     {checksum_body_and_dwords_body, 0},
     8,
     {210u, 160u, 129u, 240u, 227u, 219u, 89u,  209u, 27u,  117u, 122u, 174u, 15u,
      72u,  164u, 120u, 195u, 103u, 63u,  37u,  237u, 147u, 164u, 21u,  169u, 141u,
      201u, 229u, 45u,  186u, 70u,  97u,  116u, 63u,  64u,  197u, 188u, 242u, 173u,
      30u,  88u,  16u,  0u,   140u, 212u, 111u, 155u, 98u,  9u,   169u, 96u,  53u,
      233u, 187u, 14u,  91u,  168u, 103u, 218u, 117u, 253u, 57u,  197u, 189u},
     359,
     24},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChecksumBodyAndDwordsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChecksumBodyAndDwordsChange checksum_body_and_dwords_changes[] = {
    {checksum_body_and_dwords_folds, 0, 0x00},  {checksum_body_and_dwords_folds, 1, 0x00},
    {checksum_body_and_dwords_folds, 2, 0x00},  {checksum_body_and_dwords_folds, 3, 0x00},
    {checksum_body_and_dwords_folds, 4, 0x00},  {checksum_body_and_dwords_folds, 5, 0x00},
    {checksum_body_and_dwords_folds, 6, 0x00},  {checksum_body_and_dwords_folds, 7, 0x00},
    {checksum_body_and_dwords_folds, 8, 0x00},  {checksum_body_and_dwords_folds, 9, 0x00},
    {checksum_body_and_dwords_folds, 10, 0x00}, {checksum_body_and_dwords_folds, 11, 0x00},
    {checksum_body_and_dwords_folds, 12, 0x00}, {checksum_body_and_dwords_folds, 13, 0x00},
    {checksum_body_and_dwords_folds, 14, 0x00}, {checksum_body_and_dwords_folds, 15, 0x00},
    {checksum_body_and_dwords_folds, 16, 0x00}, {checksum_body_and_dwords_folds, 17, 0x00},
    {checksum_body_and_dwords_folds, 18, 0x00}, {checksum_body_and_dwords_folds, 19, 0x00},
    {checksum_body_and_dwords_folds, 20, 0x00}, {checksum_body_and_dwords_folds, 21, 0x00},
    {checksum_body_and_dwords_folds, 22, 0x00}, {checksum_body_and_dwords_folds, 23, 0x00},
    {checksum_body_and_dwords_folds, 0, 0x01},  {checksum_body_and_dwords_folds, 1, 0x00},
    {checksum_body_and_dwords_folds, 2, 0x00},  {checksum_body_and_dwords_folds, 3, 0x00},
    {checksum_body_and_dwords_folds, 4, 0x96},  {checksum_body_and_dwords_folds, 5, 0x96},
    {checksum_body_and_dwords_folds, 6, 0x96},  {checksum_body_and_dwords_folds, 7, 0x96},
    {checksum_body_and_dwords_folds, 8, 0x00},  {checksum_body_and_dwords_folds, 9, 0x00},
    {checksum_body_and_dwords_folds, 10, 0x00}, {checksum_body_and_dwords_folds, 11, 0x00},
    {checksum_body_and_dwords_folds, 12, 0x00}, {checksum_body_and_dwords_folds, 13, 0x00},
    {checksum_body_and_dwords_folds, 14, 0x00}, {checksum_body_and_dwords_folds, 15, 0x00},
    {checksum_body_and_dwords_folds, 16, 0x00}, {checksum_body_and_dwords_folds, 17, 0x00},
    {checksum_body_and_dwords_folds, 18, 0x00}, {checksum_body_and_dwords_folds, 19, 0x00},
    {checksum_body_and_dwords_folds, 20, 0x00}, {checksum_body_and_dwords_folds, 21, 0x00},
    {checksum_body_and_dwords_folds, 22, 0x00}, {checksum_body_and_dwords_folds, 23, 0x00},
    {checksum_body_and_dwords_folds, 0, 0x04},  {checksum_body_and_dwords_folds, 1, 0x00},
    {checksum_body_and_dwords_folds, 2, 0x00},  {checksum_body_and_dwords_folds, 3, 0x00},
    {checksum_body_and_dwords_folds, 4, 0xc2},  {checksum_body_and_dwords_folds, 5, 0xda},
    {checksum_body_and_dwords_folds, 6, 0xc8},  {checksum_body_and_dwords_folds, 7, 0xda},
    {checksum_body_and_dwords_folds, 8, 0xca},  {checksum_body_and_dwords_folds, 9, 0x54},
    {checksum_body_and_dwords_folds, 10, 0x70}, {checksum_body_and_dwords_folds, 11, 0x34},
    {checksum_body_and_dwords_folds, 12, 0xca}, {checksum_body_and_dwords_folds, 13, 0x54},
    {checksum_body_and_dwords_folds, 14, 0x70}, {checksum_body_and_dwords_folds, 15, 0x34},
    {checksum_body_and_dwords_folds, 16, 0xca}, {checksum_body_and_dwords_folds, 17, 0x54},
    {checksum_body_and_dwords_folds, 18, 0x70}, {checksum_body_and_dwords_folds, 19, 0x34},
    {checksum_body_and_dwords_folds, 20, 0xca}, {checksum_body_and_dwords_folds, 21, 0x54},
    {checksum_body_and_dwords_folds, 22, 0x70}, {checksum_body_and_dwords_folds, 23, 0x34},
    {checksum_body_and_dwords_folds, 0, 0x08},  {checksum_body_and_dwords_folds, 1, 0x00},
    {checksum_body_and_dwords_folds, 2, 0x00},  {checksum_body_and_dwords_folds, 3, 0x00},
    {checksum_body_and_dwords_folds, 4, 0x03},  {checksum_body_and_dwords_folds, 5, 0x03},
    {checksum_body_and_dwords_folds, 6, 0x1f},  {checksum_body_and_dwords_folds, 7, 0x03},
    {checksum_body_and_dwords_folds, 8, 0x03},  {checksum_body_and_dwords_folds, 9, 0x00},
    {checksum_body_and_dwords_folds, 10, 0x00}, {checksum_body_and_dwords_folds, 11, 0x00},
    {checksum_body_and_dwords_folds, 12, 0x03}, {checksum_body_and_dwords_folds, 13, 0x00},
    {checksum_body_and_dwords_folds, 14, 0x00}, {checksum_body_and_dwords_folds, 15, 0x00},
    {checksum_body_and_dwords_folds, 16, 0x02}, {checksum_body_and_dwords_folds, 17, 0x00},
    {checksum_body_and_dwords_folds, 18, 0x00}, {checksum_body_and_dwords_folds, 19, 0x00},
    {checksum_body_and_dwords_folds, 20, 0x00}, {checksum_body_and_dwords_folds, 21, 0x00},
    {checksum_body_and_dwords_folds, 22, 0x00}, {checksum_body_and_dwords_folds, 23, 0x00},
    {checksum_body_and_dwords_folds, 0, 0x0b},  {checksum_body_and_dwords_folds, 1, 0x00},
    {checksum_body_and_dwords_folds, 2, 0x00},  {checksum_body_and_dwords_folds, 3, 0x00},
    {checksum_body_and_dwords_folds, 4, 0x2d},  {checksum_body_and_dwords_folds, 6, 0x1e},
    {checksum_body_and_dwords_folds, 7, 0xfc},  {checksum_body_and_dwords_folds, 8, 0xd0},
    {checksum_body_and_dwords_folds, 9, 0x0f},  {checksum_body_and_dwords_folds, 10, 0xca},
    {checksum_body_and_dwords_folds, 11, 0x50}, {checksum_body_and_dwords_folds, 12, 0xc8},
    {checksum_body_and_dwords_folds, 13, 0xef}, {checksum_body_and_dwords_folds, 14, 0x05},
    {checksum_body_and_dwords_folds, 15, 0x4f}, {checksum_body_and_dwords_folds, 16, 0xd1},
    {checksum_body_and_dwords_folds, 17, 0x0f}, {checksum_body_and_dwords_folds, 18, 0xca},
    {checksum_body_and_dwords_folds, 19, 0x50}, {checksum_body_and_dwords_folds, 20, 0xc9},
    {checksum_body_and_dwords_folds, 21, 0xef}, {checksum_body_and_dwords_folds, 22, 0x05},
    {checksum_body_and_dwords_folds, 23, 0x4f}, {checksum_body_and_dwords_folds, 0, 0x40},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x86},
    {checksum_body_and_dwords_folds, 5, 0x74},  {checksum_body_and_dwords_folds, 6, 0x18},
    {checksum_body_and_dwords_folds, 7, 0x96},  {checksum_body_and_dwords_folds, 8, 0xdd},
    {checksum_body_and_dwords_folds, 9, 0xb7},  {checksum_body_and_dwords_folds, 10, 0xad},
    {checksum_body_and_dwords_folds, 11, 0x5a}, {checksum_body_and_dwords_folds, 12, 0x25},
    {checksum_body_and_dwords_folds, 13, 0xef}, {checksum_body_and_dwords_folds, 14, 0x66},
    {checksum_body_and_dwords_folds, 15, 0xd8}, {checksum_body_and_dwords_folds, 16, 0xc5},
    {checksum_body_and_dwords_folds, 17, 0xb7}, {checksum_body_and_dwords_folds, 18, 0xad},
    {checksum_body_and_dwords_folds, 19, 0x5a}, {checksum_body_and_dwords_folds, 20, 0x2d},
    {checksum_body_and_dwords_folds, 21, 0xee}, {checksum_body_and_dwords_folds, 22, 0x66},
    {checksum_body_and_dwords_folds, 23, 0xd8}, {checksum_body_and_dwords_folds, 0, 0x0c},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0xfa},
    {checksum_body_and_dwords_folds, 5, 0xde},  {checksum_body_and_dwords_folds, 6, 0xe8},
    {checksum_body_and_dwords_folds, 7, 0xd6},  {checksum_body_and_dwords_folds, 8, 0x38},
    {checksum_body_and_dwords_folds, 9, 0x2a},  {checksum_body_and_dwords_folds, 10, 0x8f},
    {checksum_body_and_dwords_folds, 11, 0x0d}, {checksum_body_and_dwords_folds, 12, 0x46},
    {checksum_body_and_dwords_folds, 13, 0xd6}, {checksum_body_and_dwords_folds, 14, 0xb0},
    {checksum_body_and_dwords_folds, 15, 0xfe}, {checksum_body_and_dwords_folds, 16, 0x35},
    {checksum_body_and_dwords_folds, 17, 0x2a}, {checksum_body_and_dwords_folds, 18, 0x8f},
    {checksum_body_and_dwords_folds, 19, 0x0d}, {checksum_body_and_dwords_folds, 20, 0x43},
    {checksum_body_and_dwords_folds, 21, 0xd6}, {checksum_body_and_dwords_folds, 22, 0xb0},
    {checksum_body_and_dwords_folds, 23, 0xfe}, {checksum_body_and_dwords_folds, 0, 0x28},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x35},
    {checksum_body_and_dwords_folds, 5, 0x37},  {checksum_body_and_dwords_folds, 6, 0x97},
    {checksum_body_and_dwords_folds, 7, 0xe1},  {checksum_body_and_dwords_folds, 8, 0x6b},
    {checksum_body_and_dwords_folds, 9, 0x39},  {checksum_body_and_dwords_folds, 10, 0xf0},
    {checksum_body_and_dwords_folds, 11, 0xb0}, {checksum_body_and_dwords_folds, 12, 0x99},
    {checksum_body_and_dwords_folds, 13, 0x3d}, {checksum_body_and_dwords_folds, 14, 0x4b},
    {checksum_body_and_dwords_folds, 15, 0xd8}, {checksum_body_and_dwords_folds, 16, 0x50},
    {checksum_body_and_dwords_folds, 17, 0x39}, {checksum_body_and_dwords_folds, 18, 0xf0},
    {checksum_body_and_dwords_folds, 19, 0xb0}, {checksum_body_and_dwords_folds, 20, 0x60},
    {checksum_body_and_dwords_folds, 21, 0x3e}, {checksum_body_and_dwords_folds, 22, 0x4b},
    {checksum_body_and_dwords_folds, 23, 0xd8}, {checksum_body_and_dwords_folds, 0, 0x2c},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x4c},
    {checksum_body_and_dwords_folds, 5, 0x88},  {checksum_body_and_dwords_folds, 6, 0x00},
    {checksum_body_and_dwords_folds, 7, 0x86},  {checksum_body_and_dwords_folds, 8, 0xed},
    {checksum_body_and_dwords_folds, 9, 0x70},  {checksum_body_and_dwords_folds, 10, 0xaa},
    {checksum_body_and_dwords_folds, 11, 0x55}, {checksum_body_and_dwords_folds, 12, 0xc3},
    {checksum_body_and_dwords_folds, 13, 0x99}, {checksum_body_and_dwords_folds, 14, 0x14},
    {checksum_body_and_dwords_folds, 15, 0xc6}, {checksum_body_and_dwords_folds, 16, 0xee},
    {checksum_body_and_dwords_folds, 17, 0x70}, {checksum_body_and_dwords_folds, 18, 0xaa},
    {checksum_body_and_dwords_folds, 19, 0x55}, {checksum_body_and_dwords_folds, 20, 0xfe},
    {checksum_body_and_dwords_folds, 21, 0x99}, {checksum_body_and_dwords_folds, 22, 0x14},
    {checksum_body_and_dwords_folds, 23, 0xc6}, {checksum_body_and_dwords_folds, 0, 0x0a},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x80},
    {checksum_body_and_dwords_folds, 5, 0x38},  {checksum_body_and_dwords_folds, 6, 0x99},
    {checksum_body_and_dwords_folds, 7, 0x31},  {checksum_body_and_dwords_folds, 8, 0xc1},
    {checksum_body_and_dwords_folds, 9, 0x77},  {checksum_body_and_dwords_folds, 10, 0x7d},
    {checksum_body_and_dwords_folds, 11, 0x86}, {checksum_body_and_dwords_folds, 12, 0x3d},
    {checksum_body_and_dwords_folds, 13, 0x77}, {checksum_body_and_dwords_folds, 14, 0x72},
    {checksum_body_and_dwords_folds, 15, 0x04}, {checksum_body_and_dwords_folds, 16, 0xc0},
    {checksum_body_and_dwords_folds, 17, 0x77}, {checksum_body_and_dwords_folds, 18, 0x7d},
    {checksum_body_and_dwords_folds, 19, 0x86}, {checksum_body_and_dwords_folds, 20, 0x32},
    {checksum_body_and_dwords_folds, 21, 0x77}, {checksum_body_and_dwords_folds, 22, 0x72},
    {checksum_body_and_dwords_folds, 23, 0x04}, {checksum_body_and_dwords_folds, 0, 0x05},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x8b},
    {checksum_body_and_dwords_folds, 5, 0x89},  {checksum_body_and_dwords_folds, 6, 0x83},
    {checksum_body_and_dwords_folds, 7, 0x8f},  {checksum_body_and_dwords_folds, 8, 0x9b},
    {checksum_body_and_dwords_folds, 9, 0x4a},  {checksum_body_and_dwords_folds, 10, 0x67},
    {checksum_body_and_dwords_folds, 11, 0x8b}, {checksum_body_and_dwords_folds, 12, 0x9b},
    {checksum_body_and_dwords_folds, 13, 0x4a}, {checksum_body_and_dwords_folds, 14, 0x67},
    {checksum_body_and_dwords_folds, 15, 0x8b}, {checksum_body_and_dwords_folds, 16, 0x9b},
    {checksum_body_and_dwords_folds, 17, 0x4a}, {checksum_body_and_dwords_folds, 18, 0x67},
    {checksum_body_and_dwords_folds, 19, 0x8b}, {checksum_body_and_dwords_folds, 20, 0x9b},
    {checksum_body_and_dwords_folds, 21, 0x4a}, {checksum_body_and_dwords_folds, 22, 0x67},
    {checksum_body_and_dwords_folds, 23, 0x8b}, {checksum_body_and_dwords_folds, 0, 0x1f},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0xeb},
    {checksum_body_and_dwords_folds, 5, 0x09},  {checksum_body_and_dwords_folds, 6, 0xe6},
    {checksum_body_and_dwords_folds, 7, 0x74},  {checksum_body_and_dwords_folds, 8, 0x2d},
    {checksum_body_and_dwords_folds, 9, 0x01},  {checksum_body_and_dwords_folds, 10, 0x13},
    {checksum_body_and_dwords_folds, 11, 0xf4}, {checksum_body_and_dwords_folds, 12, 0xab},
    {checksum_body_and_dwords_folds, 13, 0x03}, {checksum_body_and_dwords_folds, 14, 0x4f},
    {checksum_body_and_dwords_folds, 15, 0xf0}, {checksum_body_and_dwords_folds, 16, 0x3a},
    {checksum_body_and_dwords_folds, 17, 0x01}, {checksum_body_and_dwords_folds, 18, 0x13},
    {checksum_body_and_dwords_folds, 19, 0xf4}, {checksum_body_and_dwords_folds, 20, 0x9c},
    {checksum_body_and_dwords_folds, 21, 0x03}, {checksum_body_and_dwords_folds, 22, 0x4f},
    {checksum_body_and_dwords_folds, 23, 0xf0}, {checksum_body_and_dwords_folds, 0, 0x16},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x30},
    {checksum_body_and_dwords_folds, 5, 0x28},  {checksum_body_and_dwords_folds, 6, 0xdf},
    {checksum_body_and_dwords_folds, 7, 0x75},  {checksum_body_and_dwords_folds, 8, 0xa1},
    {checksum_body_and_dwords_folds, 9, 0xbe},  {checksum_body_and_dwords_folds, 10, 0x9d},
    {checksum_body_and_dwords_folds, 11, 0x2b}, {checksum_body_and_dwords_folds, 12, 0x4f},
    {checksum_body_and_dwords_folds, 13, 0x7a}, {checksum_body_and_dwords_folds, 14, 0x49},
    {checksum_body_and_dwords_folds, 15, 0xbb}, {checksum_body_and_dwords_folds, 16, 0xa3},
    {checksum_body_and_dwords_folds, 17, 0xbe}, {checksum_body_and_dwords_folds, 18, 0x9d},
    {checksum_body_and_dwords_folds, 19, 0x2b}, {checksum_body_and_dwords_folds, 20, 0x43},
    {checksum_body_and_dwords_folds, 21, 0x7a}, {checksum_body_and_dwords_folds, 22, 0x49},
    {checksum_body_and_dwords_folds, 23, 0xbb}, {checksum_body_and_dwords_folds, 0, 0x0b},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x1c},
    {checksum_body_and_dwords_folds, 5, 0x58},  {checksum_body_and_dwords_folds, 6, 0x19},
    {checksum_body_and_dwords_folds, 7, 0x45},  {checksum_body_and_dwords_folds, 8, 0x10},
    {checksum_body_and_dwords_folds, 9, 0x23},  {checksum_body_and_dwords_folds, 10, 0x69},
    {checksum_body_and_dwords_folds, 11, 0xca}, {checksum_body_and_dwords_folds, 12, 0x80},
    {checksum_body_and_dwords_folds, 13, 0x20}, {checksum_body_and_dwords_folds, 14, 0x56},
    {checksum_body_and_dwords_folds, 15, 0xa4}, {checksum_body_and_dwords_folds, 16, 0x11},
    {checksum_body_and_dwords_folds, 17, 0x23}, {checksum_body_and_dwords_folds, 18, 0x69},
    {checksum_body_and_dwords_folds, 19, 0xca}, {checksum_body_and_dwords_folds, 20, 0x81},
    {checksum_body_and_dwords_folds, 21, 0x20}, {checksum_body_and_dwords_folds, 22, 0x56},
    {checksum_body_and_dwords_folds, 23, 0xa4}, {checksum_body_and_dwords_folds, 0, 0x27},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0x84},
    {checksum_body_and_dwords_folds, 5, 0x96},  {checksum_body_and_dwords_folds, 6, 0xaf},
    {checksum_body_and_dwords_folds, 7, 0xf3},  {checksum_body_and_dwords_folds, 8, 0xf0},
    {checksum_body_and_dwords_folds, 9, 0x56},  {checksum_body_and_dwords_folds, 10, 0x13},
    {checksum_body_and_dwords_folds, 11, 0x8c}, {checksum_body_and_dwords_folds, 12, 0x1c},
    {checksum_body_and_dwords_folds, 13, 0x9c}, {checksum_body_and_dwords_folds, 14, 0x1c},
    {checksum_body_and_dwords_folds, 15, 0x40}, {checksum_body_and_dwords_folds, 16, 0x00},
    {checksum_body_and_dwords_folds, 17, 0x57}, {checksum_body_and_dwords_folds, 18, 0x13},
    {checksum_body_and_dwords_folds, 19, 0x8c}, {checksum_body_and_dwords_folds, 20, 0x28},
    {checksum_body_and_dwords_folds, 21, 0x9c}, {checksum_body_and_dwords_folds, 22, 0x1c},
    {checksum_body_and_dwords_folds, 23, 0x40}, {checksum_body_and_dwords_folds, 0, 0x08},
    {checksum_body_and_dwords_folds, 1, 0x00},  {checksum_body_and_dwords_folds, 2, 0x00},
    {checksum_body_and_dwords_folds, 3, 0x00},  {checksum_body_and_dwords_folds, 4, 0xcb},
    {checksum_body_and_dwords_folds, 5, 0xb3},  {checksum_body_and_dwords_folds, 6, 0xe3},
    {checksum_body_and_dwords_folds, 7, 0x83},  {checksum_body_and_dwords_folds, 8, 0xb5},
    {checksum_body_and_dwords_folds, 9, 0x7c},  {checksum_body_and_dwords_folds, 10, 0xdb},
    {checksum_body_and_dwords_folds, 11, 0xc1}, {checksum_body_and_dwords_folds, 12, 0x31},
    {checksum_body_and_dwords_folds, 13, 0x7b}, {checksum_body_and_dwords_folds, 14, 0xd8},
    {checksum_body_and_dwords_folds, 15, 0x21}, {checksum_body_and_dwords_folds, 16, 0xb6},
    {checksum_body_and_dwords_folds, 17, 0x7c}, {checksum_body_and_dwords_folds, 18, 0xdb},
    {checksum_body_and_dwords_folds, 19, 0xc1}, {checksum_body_and_dwords_folds, 20, 0x30},
    {checksum_body_and_dwords_folds, 21, 0x7b}, {checksum_body_and_dwords_folds, 22, 0xd8},
    {checksum_body_and_dwords_folds, 23, 0x21},
};
// End of reference cases gstysvqphz.

void check_recorded_checksum_dwords() {
    for (const ChecksumBodyAndDwordsCase& c : checksum_body_and_dwords_cases) {
        reader::BodyFolds folds{};
        folds.byte_length = 0xa5a5a5a5u;
        folds.byte_folds = 0xa5a5a5a5u;
        folds.dword_sum = 0xa5a5a5a5u;
        folds.dword_xor = 0xa5a5a5a5u;
        folds.dword_index_xor_sum = 0xa5a5a5a5u;
        folds.dword_index_add_xor = 0xa5a5a5a5u;
        reader::checksum_body_and_dwords(folds, c.body_data, c.length);
        uint8_t expected[sizeof folds];
        std::memset(expected, 0xa5, sizeof expected);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const ChecksumBodyAndDwordsChange& change =
                checksum_body_and_dwords_changes[c.first_change + i];
            OA_CHECK(change.buffer == checksum_body_and_dwords_folds);
            OA_CHECK(change.offset < sizeof expected);
            if (change.buffer == checksum_body_and_dwords_folds &&
                change.offset < sizeof expected) {
                expected[change.offset] = change.value;
            }
        }
        uint8_t written[sizeof folds];
        std::memcpy(written, &folds, sizeof written);
        OA_CHECK(std::memcmp(written, expected, sizeof expected) == 0);
    }
}

void check_selected_block() {
    reader::SelectedBlock block{0x11223344u, 0x55667788u};
    reader::set_selected_block(block, 0xabcdefffu);
    OA_CHECK(block.unused == 0x11223344u);
    OA_CHECK(block.selected == 0xabcdefffu);
}

void check_index_cursor() {
    uint32_t pad[6] = {10, 11, 12, 13, 14, 15};
    reader::CursorRows rows{0x11111111u, pad + 2};
    OA_CHECK(reader::index_cursor(rows, 3) == pad + 5);
    OA_CHECK(*reader::index_cursor(rows, 3) == 15u);
    OA_CHECK(reader::index_cursor(rows, -1) == pad + 1);
    OA_CHECK(rows.unused == 0x11111111u);

    reader::CursorRows empty{0, nullptr};
    OA_CHECK(reader::index_cursor(empty, 0) == nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(reader::index_cursor(empty, 3)) == 12u);
    OA_CHECK(reinterpret_cast<uintptr_t>(reader::index_cursor(empty, -1)) == 0xfffffffcU);
}

void check_four_strings() {
    OwnedText first = make_text("A", 2);
    OwnedText second = make_text("B", 0);
    OwnedText third = make_text("C", 0xff);
    OwnedText fourth = make_text("D", 1);
    lists::FourCountedStrings texts{};
    set_text(texts.text[0], first, 1);
    set_text(texts.text[1], second, 1);
    set_text(texts.text[2], third, 1);
    set_text(texts.text[3], fourth, 1);
    clear_freed();
    reader::release_four_strings(texts);
    OA_CHECK(share_of(first.text) == 1);
    OA_CHECK(std::strcmp(first.text, "A") == 0);
    OA_CHECK(share_of(fourth.text) == 0);
    OA_CHECK(std::strcmp(fourth.text, "D") == 0);
    OA_CHECK(!was_freed(first.block));
    OA_CHECK(!was_freed(fourth.block));
    OA_CHECK(freed_at(0, third.block));
    OA_CHECK(freed_at(1, second.block));
    OA_CHECK(texts.text[0].text == nullptr);
    OA_CHECK(texts.text[0].length == 0u);
    OA_CHECK(texts.text[0].capacity == 0u);
    OA_CHECK(lead_kept(texts.text[0]));
    OA_CHECK(texts.text[3].text == nullptr);
    OA_CHECK(texts.text[1].text == nullptr);
    OA_CHECK(texts.text[2].text == nullptr);
    ::operator delete(first.block);
    ::operator delete(fourth.block);
}

void check_clear_string_list() {
    OwnedText kept = make_text("K", 2);
    auto* sentinel = new lists::WideNode{};
    sentinel->next = sentinel;
    sentinel->previous = sentinel;
    auto* node = new lists::WideNode{};
    node->next = sentinel;
    node->previous = sentinel;
    sentinel->next = node;
    sentinel->previous = node;
    set_text(node->texts.text[0], kept, 1);
    lists::WideList list{};
    list.tag = 0x3c;
    list.gap[0] = 0x3c;
    list.gap[1] = 0x3c;
    list.gap[2] = 0x3c;
    list.head = sentinel;
    list.count = 9;
    clear_freed();
    reader::clear_string_list(list);
    OA_CHECK(share_of(kept.text) == 1);
    OA_CHECK(freed_at(0, node));
    OA_CHECK(freed_at(1, sentinel));
    OA_CHECK(list.head == nullptr);
    OA_CHECK(list.count == 0u);
    OA_CHECK(list.tag == 0x3c);
    OA_CHECK(list.gap[0] == 0x3c);
    OA_CHECK(list.gap[1] == 0x3c);
    OA_CHECK(list.gap[2] == 0x3c);
    ::operator delete(kept.block);

    auto* only = new lists::WideNode{};
    only->next = only;
    only->previous = only;
    lists::WideList empty{};
    empty.head = only;
    empty.count = 4;
    clear_freed();
    reader::clear_string_list(empty);
    OA_CHECK(freed_at(0, only));
    OA_CHECK(g_freed_count == 1);
    OA_CHECK(empty.head == nullptr);
    OA_CHECK(empty.count == 0);
}

void check_clear_nested_lists() {
    OwnedText label = make_text("L", 2);
    OwnedText child = make_text("C", 0);
    auto* outer = new lists::NarrowNode{};
    outer->next = outer;
    outer->previous = outer;
    auto* node = new lists::NarrowNode{};
    node->next = outer;
    node->previous = outer;
    outer->next = node;
    outer->previous = node;
    node->group.mark = 0x11111111u;
    set_text(node->group.name, label, 1);
    auto* child_sentinel = new lists::WideNode{};
    child_sentinel->next = child_sentinel;
    child_sentinel->previous = child_sentinel;
    auto* child_node = new lists::WideNode{};
    child_node->next = child_sentinel;
    child_node->previous = child_sentinel;
    child_sentinel->next = child_node;
    child_sentinel->previous = child_node;
    set_text(child_node->texts.text[0], child, 1);
    node->group.nodes.head = child_sentinel;
    node->group.nodes.count = 1;
    lists::NarrowList list{};
    list.tag = 0x22;
    list.gap[0] = 0x22;
    list.gap[1] = 0x22;
    list.gap[2] = 0x22;
    list.head = outer;
    list.count = 3;
    clear_freed();
    reader::clear_nested_lists(list);
    OA_CHECK(share_of(label.text) == 1);
    OA_CHECK(std::strcmp(label.text, "L") == 0);
    OA_CHECK(freed_at(0, child.block));
    OA_CHECK(freed_at(1, child_node));
    OA_CHECK(freed_at(2, child_sentinel));
    OA_CHECK(freed_at(3, node));
    OA_CHECK(freed_at(4, outer));
    OA_CHECK(!was_freed(label.block));
    OA_CHECK(list.head == nullptr);
    OA_CHECK(list.count == 0u);
    OA_CHECK(list.tag == 0x22);
    OA_CHECK(list.gap[0] == 0x22);
    OA_CHECK(list.gap[1] == 0x22);
    OA_CHECK(list.gap[2] == 0x22);
    ::operator delete(label.block);
}

struct OpenLog {
    int archived = 0;
    int loose = 0;
    int size_calls = 0;
    int seek_at = -1;
    int read_size = -1;
    int read_result = 0;
    int flag_result = 0;
    int described = 0;
    int describe_flag = -1;
    int describe_size = -1;
    void* describe_buffer = nullptr;
    void* read_buffer = nullptr;
    const char* describe_path = nullptr;
    int closed = 0;
    int size_result = 0;
    void* opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
};

OpenLog g_open;

void* open_archived(void*, const char* path) {
    g_open.archived += 1;
    OA_CHECK(std::strcmp(path, "units.tdf") == 0);
    return g_open.opened;
}

void* open_loose(void*, const char* path) {
    g_open.loose += 1;
    OA_CHECK(std::strcmp(path, "units.tdf") == 0);
    return g_open.opened;
}

int32_t file_size(void*, void* file) {
    g_open.size_calls += 1;
    OA_CHECK(file == g_open.opened);
    return g_open.size_result;
}

void seek_file(void*, void* file, int32_t position) {
    OA_CHECK(file == g_open.opened);
    g_open.seek_at = position;
}

int32_t read_file(void*, void* file, void* buffer, int32_t size) {
    OA_CHECK(file == g_open.opened);
    g_open.read_buffer = buffer;
    g_open.read_size = size;
    return g_open.read_result;
}

int32_t file_flag(void*, void* file) {
    OA_CHECK(file == g_open.opened);
    return g_open.flag_result;
}

void describe_file(
    void*, reader::DefinitionDocument&, void* buffer, int32_t size, int32_t flag, const char* path
) {
    g_open.described += 1;
    g_open.describe_buffer = buffer;
    g_open.describe_size = size;
    g_open.describe_flag = flag;
    g_open.describe_path = path;
}

void close_file(void*, void* file) {
    OA_CHECK(file == g_open.opened);
    g_open.closed += 1;
}

reader::OpenPathHooks open_hooks() {
    reader::OpenPathHooks hooks{};
    hooks.open_archived = open_archived;
    hooks.open_loose = open_loose;
    hooks.file_size = file_size;
    hooks.seek = seek_file;
    hooks.read = read_file;
    hooks.file_flag = file_flag;
    hooks.describe = describe_file;
    hooks.close = close_file;
    return hooks;
}

void check_open_path() {
    reader::DefinitionDocument document{};
    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.loose == 0);
    OA_CHECK(g_open.seek_at == 0);
    OA_CHECK(g_open.read_size == 4);
    OA_CHECK(g_open.described == 1);
    OA_CHECK(g_open.describe_flag == 1);
    OA_CHECK(g_open.describe_size == 4);
    OA_CHECK(g_open.describe_buffer == g_open.read_buffer);
    OA_CHECK(g_open.describe_buffer != nullptr);
    OA_CHECK(std::strcmp(g_open.describe_path, "units.tdf") == 0);
    OA_CHECK(g_open.closed == 1);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 7;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 1, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 0);
    OA_CHECK(g_open.loose == 1);
    OA_CHECK(g_open.describe_flag == 7);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 0x100u, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.loose == 0);

    g_open = {};
    g_open.size_result = 0;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    reader::OpenPathHooks no_read = open_hooks();
    no_read.seek = nullptr;
    no_read.read = nullptr;
    no_read.file_flag = nullptr;
    no_read.describe = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 1, no_read) == 0);
    OA_CHECK(g_open.closed == 1);
    OA_CHECK(g_open.described == 0);

    g_open = {};
    g_open.size_result = -1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 1, no_read) == 0);
    OA_CHECK(g_open.closed == 1);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = -1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    reader::OpenPathHooks failed_read = open_hooks();
    failed_read.file_flag = nullptr;
    failed_read.describe = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 0, failed_read) == 0);
    OA_CHECK(g_open.seek_at == 0);
    OA_CHECK(g_open.read_size == 4);
    OA_CHECK(g_open.closed == 1);
    OA_CHECK(g_open.described == 0);

    g_open = {};
    g_open.opened = nullptr;
    reader::OpenPathHooks failed_open = open_hooks();
    failed_open.file_size = nullptr;
    failed_open.close = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 0, failed_open) == 0);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.closed == 0);
}

// Reference cases, generated: set zgqjxjjhnh, 2 cases. Do not edit by hand.
enum FileArchivedBuffer : int8_t { file_archived_opened };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FileArchivedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FileArchivedCase {
    const char* name{};
    FileArchivedRef file{};
    uint32_t opened_archive{};
    int32_t result{};
};

inline constexpr FileArchivedCase file_archived_cases[] = {
    {"loose file", {file_archived_opened, 0}, 1u, 0},
    {"archived file", {file_archived_opened, 0}, 1u, 1},
};
// End of reference cases zgqjxjjhnh.

/// What the description of a mounted file was handed.
struct AssetOpen : reader::AssetSource {
    int described = 0;
    int32_t flag = -1;
    std::string text;

    int32_t open(const char* path) {
        described = 0;
        flag = -1;
        text.clear();
        auto hooks = reader::asset_open_hooks(*this);
        hooks.describe = [](void* context,
                            reader::DefinitionDocument&,
                            void* buffer,
                            int32_t size,
                            int32_t archived,
                            const char*) {
            auto& log = static_cast<AssetOpen&>(*static_cast<reader::AssetSource*>(context));
            log.described += 1;
            log.flag = archived;
            log.text.assign(static_cast<const char*>(buffer), static_cast<std::size_t>(size));
        };
        reader::DefinitionDocument document{};
        return reader::open_path(document, path, 0, hooks);
    }
};

void check_asset_open() {
    namespace fs = std::filesystem;
    constexpr std::string_view loose = "[LOOSE]{Key=1;}";
    constexpr std::string_view packed = "[PACKED]{Key=22;}";
    const auto folder = oa::test::make_scratch_directory("definition-open");
    fs::create_directories(folder / "gamedata");
    fs::create_directories(folder / "pack");
    std::ofstream(folder / "gamedata" / "loose.tdf", std::ios::binary) << loose;
    std::ofstream(folder / "gamedata" / "empty.tdf", std::ios::binary);
    std::ofstream(folder / "pack" / "lost.tdf", std::ios::binary) << loose;
    const oa::HpiWriteFile file{"gamedata/packed.tdf", {packed.begin(), packed.end()}};
    const auto bytes = oa::write_hpi({&file, 1});
    std::ofstream(folder / "packed.hpi", std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    oa::test::write_damaged_archive(folder / "damaged.hpi", "gamedata/damaged.tdf", packed);
    {
        oa::AssetStore store(folder);
        store.mount(folder / "packed.hpi");
        store.mount(folder / "damaged.hpi");
        oa::PackLayerSpec layer{};
        layer.location = folder / "pack";
        layer.files.push_back({"gamedata/lost.tdf", "lost.tdf"});
        layer.label = "definitions";
        OA_CHECK(store.mount_pack_layer(std::move(layer)));
        fs::remove(folder / "pack" / "lost.tdf");

        AssetOpen opened;
        opened.store = &store;
        OA_CHECK(opened.open("gamedata/loose.tdf") == 1);
        OA_CHECK(opened.described == 1 && opened.text == loose);
        OA_CHECK(opened.flag == file_archived_cases[0].result);
        OA_CHECK(opened.open("GameData\\Packed.TDF") == 1);
        OA_CHECK(opened.described == 1 && opened.text == packed);
        OA_CHECK(opened.flag == file_archived_cases[1].result);
        OA_CHECK(!opened.failed);

        for (const char* path : {"gamedata/lost.tdf", "gamedata/damaged.tdf"}) {
            OA_CHECK(opened.open(path) == 0);
            OA_CHECK(opened.described == 0);
            OA_CHECK(opened.failed);
        }
        for (const char* path : {"gamedata/absent.tdf", "gamedata/empty.tdf"}) {
            OA_CHECK(opened.open(path) == 0);
            OA_CHECK(opened.described == 0);
            OA_CHECK(!opened.failed);
        }

        // A file shorter than the size asked for is not described from unset bytes.
        const auto hooks = reader::asset_open_hooks(opened);
        void* handle = hooks.open_archived(hooks.context, "gamedata/loose.tdf");
        OA_CHECK(handle != nullptr);
        if (handle != nullptr) {
            char buffer[loose.size() + 1]{};
            OA_CHECK(hooks.read(hooks.context, handle, buffer, sizeof buffer) == -1);
            OA_CHECK(opened.failed);
            hooks.close(hooks.context, handle);
        }
        OA_CHECK(hooks.open_loose == nullptr && hooks.describe == nullptr);
    }
    fs::remove_all(folder);

    char path[32]{};
    reader::write_base_path(nullptr, "side", path, "gamedata", "interface", "TDF");
    OA_CHECK(std::strcmp(path, "gamedata\\interface.TDF") == 0);
    OA_CHECK(reader::base_variant(nullptr) == nullptr);
}

struct BookLog {
    const char* steps[48]{};
    int count = 0;
    char directory[300]{};
    char save[300]{};
    int mode = -1;
    int shown = -1;
    const char* caption = nullptr;
    const char* label_name = nullptr;
    const char* label_kind = nullptr;
    reader::SessionMarker* prepared = nullptr;
    reader::SessionMarker* armed = nullptr;
    reader::SessionMarker* released = nullptr;
    reader::BookWindow* refreshed = nullptr;
    reader::BookWindow* chapter = nullptr;
    int key_fallback = -1;
    const char* key_name = nullptr;
    int present = 0;
    int value = 0;
    bool header_null = false;
    reader::SaveHeader* header = nullptr;
    bool header_released = false;
    reader::CampaignBook books[4]{};
    int book_count = 1;
    int book_index = 0;
    reader::MissionPlace mission{};
    void* label = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    int size = 0;
};

BookLog g_book;

void note(const char* step) {
    if (g_book.count < 48) {
        g_book.steps[g_book.count] = step;
        g_book.count += 1;
    }
}

void make_directories(void*, const char* path) {
    note("directories");
    std::snprintf(g_book.directory, sizeof g_book.directory, "%s", path);
}

void prepare_session(void*, reader::SessionMarker* session) {
    note("prepare");
    g_book.prepared = session;
}

void arm_session(void*, reader::SessionMarker* session, int32_t mode) {
    note("arm");
    g_book.armed = session;
    g_book.mode = mode;
}

void load_book_files(void*, const char* book_file, const char* detail) {
    note("load");
    OA_CHECK(std::strcmp(detail, "detail") == 0);
    OA_CHECK(book_file != nullptr);
}

void refresh_window(void*, reader::BookWindow* window) {
    note("refresh");
    g_book.refreshed = window;
}

void* find_static(void*, reader::BookWindow*, const char* name, const char* kind) {
    note("find");
    g_book.label_name = name;
    g_book.label_kind = kind;
    return g_book.label;
}

void set_caption(void*, void*, const char* text, int32_t shown) {
    note("caption");
    g_book.caption = text;
    g_book.shown = shown;
}

const reader::CampaignBook* current_book(void*) {
    note("book");
    const int index = g_book.book_index;
    if (g_book.book_index + 1 < g_book.book_count) {
        g_book.book_index += 1;
    }
    return &g_book.books[index];
}

const reader::MissionPlace* current_mission(void*) {
    note("mission");
    return &g_book.mission;
}

void advance_mission(void*, const reader::CampaignBook*) {
    note("advance");
    g_book.mission.index += 1;
}

int32_t loose_file_size(void*, const char* path) {
    note("size");
    std::snprintf(g_book.save, sizeof g_book.save, "%s", path);
    return g_book.size;
}

reader::SaveHeader* read_save_header(void*, const char*) {
    note("header");
    if (g_book.header_null) {
        return nullptr;
    }
    return g_book.header;
}

int32_t save_key_present(void*, reader::SaveHeader*, const char* key) {
    note("present");
    g_book.key_name = key;
    return g_book.present;
}

int32_t save_key_value(void*, reader::SaveHeader*, const char* key, int32_t fallback) {
    note("value");
    OA_CHECK(std::strcmp(key, "Victory") == 0);
    g_book.key_fallback = fallback;
    return g_book.value;
}

void release_save_header(void*, reader::SaveHeader* header) {
    note("release-save");
    OA_CHECK(header == g_book.header);
    g_book.header_released = true;
}

void show_chapter(void*, reader::BookWindow* window) {
    note("chapter");
    g_book.chapter = window;
}

void release_session(void*, reader::SessionMarker* session) {
    note("session");
    g_book.released = session;
}

reader::BookLoadHooks book_hooks() {
    reader::BookLoadHooks hooks{};
    hooks.make_directories = make_directories;
    hooks.prepare_session = prepare_session;
    hooks.arm_session = arm_session;
    hooks.load_book_files = load_book_files;
    hooks.refresh_window = refresh_window;
    hooks.find_static = find_static;
    hooks.set_caption = set_caption;
    hooks.current_book = current_book;
    hooks.current_mission = current_mission;
    hooks.advance_mission = advance_mission;
    hooks.loose_file_size = loose_file_size;
    hooks.read_save_header = read_save_header;
    hooks.save_key_present = save_key_present;
    hooks.save_key_value = save_key_value;
    hooks.release_save_header = release_save_header;
    hooks.show_chapter = show_chapter;
    hooks.release_session = release_session;
    return hooks;
}

void reset_book() {
    g_book = {};
    g_book.label = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    g_book.book_count = 1;
    g_book.header = new reader::SaveHeader{};
}

bool step_is(int index, const char* name) {
    return index < g_book.count && std::strcmp(g_book.steps[index], name) == 0;
}

int count_step(const char* name) {
    int count = 0;
    for (int i = 0; i < g_book.count; ++i) {
        if (std::strcmp(g_book.steps[i], name) == 0) {
            count += 1;
        }
    }
    return count;
}

void check_campaign_book() {
    reader::BookWindow window{};
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 5;
    g_book.size = 0;
    reader::load_campaign_book(window, "Book of Darien.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.directory, "SavedGames\\Book of Darien.tdf") == 0);
    OA_CHECK(g_book.mode == 1);
    OA_CHECK(std::strcmp(g_book.label_name, "BookName") == 0);
    OA_CHECK(std::strcmp(g_book.label_kind, "Static") == 0);
    OA_CHECK(std::strcmp(g_book.caption, "Book of Darien.tdf") == 0);
    OA_CHECK(g_book.shown == 1);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    OA_CHECK(g_book.prepared == g_book.armed);
    OA_CHECK(g_book.prepared == g_book.released);
    OA_CHECK(g_book.refreshed == &window);
    OA_CHECK(g_book.chapter == &window);
    OA_CHECK(step_is(0, "directories"));
    OA_CHECK(step_is(1, "prepare"));
    OA_CHECK(step_is(2, "arm"));
    OA_CHECK(step_is(3, "load"));
    OA_CHECK(step_is(4, "refresh"));
    OA_CHECK(step_is(5, "find"));
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("header") == 0);
    OA_CHECK(count_step("chapter") == 1);
    OA_CHECK(count_step("session") == 1);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "Book of Darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 9;
    g_book.size = 0;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.directory, "SavedGames\\arg.tdf") == 0);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    OA_CHECK(std::strcmp(g_book.caption, "arg.tdf") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "BOOK OF DARIEN.TDF";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 9;
    g_book.size = 0;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "other.tdf";
    g_book.books[1].name = "iron.tdf";
    g_book.books[0].mission_count = 0;
    g_book.books[1].mission_count = 0;
    g_book.book_count = 2;
    g_book.size = 8;
    g_book.header_null = true;
    reader::load_campaign_book(window, "other.tdf", "detail", nullptr, book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\\\highwaterEXPiron.tdf.tak") == 0);
    OA_CHECK(count_step("book") == 2);
    OA_CHECK(count_step("header") == 1);
    OA_CHECK(count_step("chapter") == 0);
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("mission") == 0);
    OA_CHECK(count_step("session") == 1);
    OA_CHECK(g_book.released != nullptr);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 0;
    clear_freed();
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXPiron.tdf.tak") == 0);
    OA_CHECK(std::strcmp(g_book.key_name, "Victory") == 0);
    OA_CHECK(g_book.key_fallback == 0);
    OA_CHECK(g_book.header_released);
    OA_CHECK(was_freed(g_book.header));
    OA_CHECK(count_step("advance") == 1);
    OA_CHECK(count_step("chapter") == 1);
    OA_CHECK(g_book.mission.index == 1);

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 0;
    g_book.value = 5;
    reader::BookLoadHooks absent = book_hooks();
    absent.save_key_value = nullptr;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", absent);
    OA_CHECK(count_step("value") == 0);
    OA_CHECK(count_step("advance") == 2);
    OA_CHECK(g_book.mission.index == 2);
    OA_CHECK(was_freed(g_book.header));

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 1;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 7;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 1);
    OA_CHECK(g_book.key_fallback == 0);
    OA_CHECK(was_freed(g_book.header));

    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 0;
    g_book.size = 0;
    g_book.label = nullptr;
    reader::BookLoadHooks unlabeled = book_hooks();
    unlabeled.set_caption = nullptr;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", unlabeled);
    OA_CHECK(count_step("caption") == 0);
    OA_CHECK(count_step("advance") == 3);
    OA_CHECK(g_book.mission.index == 3);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "[ook of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    g_book.label = nullptr;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", unlabeled);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXP[ook of darien.tdf.tak") == 0);
    ::operator delete(g_book.header);

    char long_name[245];
    std::memset(long_name, 'n', 244);
    long_name[244] = '\0';
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 1;
    g_book.size = 0;
    reader::load_campaign_book(window, long_name, "detail", "Ada", book_hooks());
    char expected[256];
    std::memcpy(expected, "SavedGames\\", 11);
    std::memcpy(expected + 11, long_name, 244);
    expected[255] = '\0';
    OA_CHECK(std::memcmp(g_book.directory, expected, 256) == 0);
    ::operator delete(g_book.header);
}

// Cases from the review. Every expected value is the program's.
int g_order = 0;
int g_loading_at = 0;
int g_start_at = 0;

void ordered_loading(void*, uint8_t) {
    g_order += 1;
    g_loading_at = g_order;
}

int32_t ordered_start(void*, int32_t, int32_t) {
    g_order += 1;
    g_start_at = g_order;
    return 1;
}

int32_t read_after_seek(void* context, void* file, void* buffer, int32_t size) {
    OA_CHECK(g_open.seek_at == 0);
    return read_file(context, file, buffer, size);
}

void seek_before_read(void* context, void* file, int32_t position) {
    OA_CHECK(g_open.read_size == -1);
    seek_file(context, file, position);
}

const char* g_loaded_book = nullptr;

void load_book_files_noted(void* context, const char* book_file, const char* detail) {
    g_loaded_book = book_file;
    load_book_files(context, book_file, detail);
}

void release_save_before_free(void* context, reader::SaveHeader* header) {
    OA_CHECK(!was_freed(header));
    release_save_header(context, header);
}

bool steps_from(int first, const char* const* names, int count) {
    if (first + count != g_book.count) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (!step_is(first + i, names[i])) {
            return false;
        }
    }
    return true;
}

int first_step(const char* name) {
    for (int i = 0; i < g_book.count; ++i) {
        if (std::strcmp(g_book.steps[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

void check_review_cases() {
    reader::BodyFolds folds{};
    const uint8_t rising[] = {0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00};
    reader::checksum_body_and_dwords(folds, rising, 8);
    OA_CHECK(folds.byte_length == 8u);
    OA_CHECK(folds.byte_folds == 0x031f0303u);
    OA_CHECK(folds.dword_sum == 3u);
    OA_CHECK(folds.dword_xor == 3u);
    OA_CHECK(folds.dword_index_xor_sum == 2u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    {
        OwnedText first = make_text("A", 0);
        OwnedText second = make_text("B", 0xff);
        OwnedText third = make_text("C", 0);
        OwnedText fourth = make_text("D", 0xff);
        lists::FourCountedStrings texts{};
        set_text(texts.text[0], first, 1);
        set_text(texts.text[1], second, 1);
        set_text(texts.text[2], third, 1);
        set_text(texts.text[3], fourth, 1);
        clear_freed();
        reader::release_four_strings(texts);
        OA_CHECK(g_freed_count == 4);
        OA_CHECK(freed_at(0, fourth.block));
        OA_CHECK(freed_at(1, third.block));
        OA_CHECK(freed_at(2, second.block));
        OA_CHECK(freed_at(3, first.block));
    }
    {
        OwnedText label = make_text("L", 0);
        OwnedText child = make_text("C", 0);
        auto* outer = new lists::NarrowNode{};
        outer->next = outer;
        outer->previous = outer;
        auto* node = new lists::NarrowNode{};
        node->next = outer;
        node->previous = outer;
        outer->next = node;
        outer->previous = node;
        set_text(node->group.name, label, 1);
        auto* child_sentinel = new lists::WideNode{};
        auto* child_node = new lists::WideNode{};
        child_node->next = child_sentinel;
        child_node->previous = child_sentinel;
        child_sentinel->next = child_node;
        child_sentinel->previous = child_node;
        set_text(child_node->texts.text[0], child, 1);
        node->group.nodes.head = child_sentinel;
        node->group.nodes.count = 1;
        lists::NarrowList list{};
        list.head = outer;
        list.count = 1;
        clear_freed();
        reader::clear_nested_lists(list);
        OA_CHECK(g_freed_count == 6);
        OA_CHECK(freed_at(0, child.block));
        OA_CHECK(freed_at(1, child_node));
        OA_CHECK(freed_at(2, child_sentinel));
        OA_CHECK(freed_at(3, label.block));
        OA_CHECK(freed_at(4, node));
        OA_CHECK(freed_at(5, outer));
    }
    {
        reader::CatalogueHooks hooks{};
        hooks.set_loading = ordered_loading;
        hooks.start_catalogue = ordered_start;
        g_order = 0;
        OA_CHECK(reader::start_unit_catalogue(hooks) == 1);
        OA_CHECK(g_loading_at == 1);
        OA_CHECK(g_start_at == 2);
    }
    {
        reader::DefinitionDocument document{};
        const uint32_t loose_flags[] = {2u, 0x80u, 0xffu};
        for (uint32_t flag : loose_flags) {
            g_open = {};
            g_open.size_result = 4;
            OA_CHECK(reader::open_path(document, "units.tdf", flag, open_hooks()) == 1);
            OA_CHECK(g_open.loose == 1);
            OA_CHECK(g_open.archived == 0);
        }
        g_open = {};
        g_open.size_result = 4;
        OA_CHECK(reader::open_path(document, "units.tdf", 0x200u, open_hooks()) == 1);
        OA_CHECK(g_open.archived == 1);
        OA_CHECK(g_open.loose == 0);

        g_open = {};
        g_open.size_result = 1;
        reader::OpenPathHooks ordered = open_hooks();
        ordered.read = read_after_seek;
        ordered.seek = seek_before_read;
        OA_CHECK(reader::open_path(document, "units.tdf", 1, ordered) == 1);
        OA_CHECK(g_open.read_size == 1);
        OA_CHECK(g_open.describe_size == 1);
        OA_CHECK(g_open.closed == 1);

        const int32_t failed[] = {-2, INT32_MIN};
        for (int32_t result : failed) {
            g_open = {};
            g_open.size_result = 4;
            g_open.read_result = result;
            OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 0);
            OA_CHECK(g_open.described == 0);
            OA_CHECK(g_open.closed == 1);
        }
        g_open = {};
        g_open.size_result = 4;
        g_open.read_result = INT32_MAX;
        OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 1);
        OA_CHECK(g_open.described == 1);
    }
    reader::BookWindow window{};
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.size = INT32_MIN;
    g_book.present = 1;
    g_book.value = 0;
    reader::BookLoadHooks checked = book_hooks();
    checked.load_book_files = load_book_files_noted;
    checked.release_save_header = release_save_before_free;
    clear_freed();
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", checked);
    OA_CHECK(std::strcmp(g_loaded_book, "other.tdf") == 0);
    OA_CHECK(count_step("header") == 1);
    OA_CHECK(was_freed(g_book.header));
    {
        const char* const tail[] = {
            "release-save",
            "book",
            "mission",
            "book",
            "advance",
            "book",
            "mission",
            "chapter",
            "session"
        };
        OA_CHECK(steps_from(first_step("release-save"), tail, 9));
    }
    const int32_t presents[] = {0x100, -1};
    for (int32_t present : presents) {
        reset_book();
        g_book.books[0].name = "iron.tdf";
        g_book.books[0].mission_count = 2;
        g_book.size = 4;
        g_book.present = present;
        g_book.value = 0;
        reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
        OA_CHECK(count_step("value") == 1);
        OA_CHECK(count_step("advance") == 1);
    }
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = INT32_MIN;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 2);
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 2;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("chapter") == 1);
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 3;
    g_book.size = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 0);
    ::operator delete(g_book.header);
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.size = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    {
        const char* const tail[] = {
            "size",
            "book",
            "mission",
            "book",
            "advance",
            "book",
            "mission",
            "book",
            "advance",
            "book",
            "mission",
            "chapter",
            "session"
        };
        OA_CHECK(steps_from(first_step("size"), tail, 13));
    }
    ::operator delete(g_book.header);
    reset_book();
    g_book.books[0].name = nullptr;
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXP.tak") == 0);
    OA_CHECK(count_step("book") == 3);
    ::operator delete(g_book.header);
}

uint8_t g_loading = 0;
int32_t g_stack = -2;
int32_t g_argument = -2;
int32_t g_started = 0;

void set_loading(void*, uint8_t loading) {
    g_loading = loading;
}

int32_t start_catalogue(void*, int32_t stack, int32_t argument) {
    g_stack = stack;
    g_argument = argument;
    return g_started;
}

void check_unit_catalogue() {
    reader::CatalogueHooks hooks{};
    hooks.set_loading = set_loading;
    hooks.start_catalogue = start_catalogue;
    const int32_t results[] = {0, 1, -1};
    for (int32_t result : results) {
        g_loading = 0;
        g_stack = -2;
        g_argument = -2;
        g_started = result;
        OA_CHECK(reader::start_unit_catalogue(hooks) == result);
        OA_CHECK(g_loading == 1);
        OA_CHECK(g_stack == 0);
        OA_CHECK(g_argument == 0);
    }
}

#ifndef _WIN32
void check_unset_hook_ends_the_program() {
    std::fflush(stdout);
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            reader::BookWindow window{};
            reader::BookLoadHooks hooks{};
            reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", hooks);
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, "not implemented: make_directories") != nullptr);
}

void check_overlong_book_path_ends_the_program() {
    std::fflush(stdout);
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            char book_file[246];
            std::memset(book_file, 'n', 245);
            book_file[245] = '\0';
            reader::BookWindow window{};
            reader::BookLoadHooks hooks{};
            reader::load_campaign_book(window, book_file, "detail", "Ada", hooks);
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, "path full: book path") != nullptr);
}

// Runs a book load in a child process and checks that it ends naming `message`.
void check_book_load_ends(
    const char* book_file, const char* book_name, const char* account, const char* message
) {
    std::fflush(stdout);
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            reset_book();
            g_book.books[0].name = book_name;
            g_book.books[0].mission_count = 0;
            g_book.size = 0;
            reader::BookWindow window{};
            reader::load_campaign_book(window, book_file, "detail", account, book_hooks());
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0) {
            break;
        }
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

void check_overlong_save_paths_end_the_program() {
    // A save file of 255 characters fits; 256 ends the program.
    char name[241];
    std::memset(name, 'b', 240);
    name[240] = '\0';
    check_book_load_ends("arg.tdf", name, "Ada", "path full: save file");
    name[239] = '\0';
    check_book_load_ends("arg.tdf", name, "Ada", "path full: save path");

    // A save path of 255 characters fits; 256 ends the program.
    char account[232];
    std::memset(account, 'a', 231);
    account[231] = '\0';
    check_book_load_ends("arg.tdf", "book of darien.tdf", account, "path full: save path");
    account[230] = '\0';
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    reader::BookWindow window{};
    reader::load_campaign_book(window, "arg.tdf", "detail", account, book_hooks());
    OA_CHECK(std::strlen(g_book.save) == 255);
    OA_CHECK(std::strncmp(g_book.save + 242, "highwater.tak", 14) == 0);
    ::operator delete(g_book.header);
}
#endif

} // namespace

// The release below hands blocks to std::free, so blocks come from std::malloc:
// allocation and release go through the same owner.
void* operator new(std::size_t size) {
    if (void* pointer = std::malloc(size == 0 ? 1 : size))
        return pointer;
    throw std::bad_alloc();
}

void operator delete(void* pointer) noexcept {
    if (pointer != nullptr && g_freed_count < kLogCap) {
        g_freed[g_freed_count] = pointer;
        g_freed_count += 1;
    }
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    ::operator delete(pointer);
}

int main() {
    check_list_is_empty();
    check_checksum_body();
    check_checksum_dwords();
    check_recorded_checksum_dwords();
    check_selected_block();
    check_index_cursor();
    check_four_strings();
    check_clear_string_list();
    check_clear_nested_lists();
    check_open_path();
    check_asset_open();
    check_unit_catalogue();
    check_campaign_book();
    check_review_cases();
#ifndef _WIN32
    check_unset_hook_ends_the_program();
    check_overlong_book_path_ends_the_program();
    check_overlong_save_paths_end_the_program();
#endif
    return oa::test::check_exit_status();
}
