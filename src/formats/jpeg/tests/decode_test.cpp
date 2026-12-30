// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A small colour picture, a picture past the size limit, and bytes that are
// not a picture. The picture is 8 by 8, red rising across a row and green
// rising down a column. A progressive picture is built here so a claimed
// size past the limit can be refused without a stored file.

#include "oa/formats/jpeg.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <vector>

#if defined(__APPLE__) || defined(__linux__)
#include <sys/resource.h>
#endif

extern "C" {
#include "jpeglib.h"
}

namespace jpeg = oa::formats::jpeg;

static const uint8_t kPicture[] = {
    255, 216, 255, 224, 0,   16,  74,  70,  73,  70,  0,   1,   1,   0,   0,   1,   0,   1,   0,
    0,   255, 219, 0,   67,  0,   3,   2,   2,   3,   2,   2,   3,   3,   3,   3,   4,   3,   3,
    4,   5,   8,   5,   5,   4,   4,   5,   10,  7,   7,   6,   8,   12,  10,  12,  12,  11,  10,
    11,  11,  13,  14,  18,  16,  13,  14,  17,  14,  11,  11,  16,  22,  16,  17,  19,  20,  21,
    21,  21,  12,  15,  23,  24,  22,  20,  24,  18,  20,  21,  20,  255, 219, 0,   67,  1,   3,
    4,   4,   5,   4,   5,   9,   5,   5,   9,   20,  13,  11,  13,  20,  20,  20,  20,  20,  20,
    20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,
    20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,  20,
    20,  20,  20,  20,  20,  20,  255, 192, 0,   17,  8,   0,   8,   0,   8,   3,   1,   34,  0,
    2,   17,  1,   3,   17,  1,   255, 196, 0,   31,  0,   0,   1,   5,   1,   1,   1,   1,   1,
    1,   0,   0,   0,   0,   0,   0,   0,   0,   1,   2,   3,   4,   5,   6,   7,   8,   9,   10,
    11,  255, 196, 0,   181, 16,  0,   2,   1,   3,   3,   2,   4,   3,   5,   5,   4,   4,   0,
    0,   1,   125, 1,   2,   3,   0,   4,   17,  5,   18,  33,  49,  65,  6,   19,  81,  97,  7,
    34,  113, 20,  50,  129, 145, 161, 8,   35,  66,  177, 193, 21,  82,  209, 240, 36,  51,  98,
    114, 130, 9,   10,  22,  23,  24,  25,  26,  37,  38,  39,  40,  41,  42,  52,  53,  54,  55,
    56,  57,  58,  67,  68,  69,  70,  71,  72,  73,  74,  83,  84,  85,  86,  87,  88,  89,  90,
    99,  100, 101, 102, 103, 104, 105, 106, 115, 116, 117, 118, 119, 120, 121, 122, 131, 132, 133,
    134, 135, 136, 137, 138, 146, 147, 148, 149, 150, 151, 152, 153, 154, 162, 163, 164, 165, 166,
    167, 168, 169, 170, 178, 179, 180, 181, 182, 183, 184, 185, 186, 194, 195, 196, 197, 198, 199,
    200, 201, 202, 210, 211, 212, 213, 214, 215, 216, 217, 218, 225, 226, 227, 228, 229, 230, 231,
    232, 233, 234, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 255, 196, 0,   31,  1,   0,
    3,   1,   1,   1,   1,   1,   1,   1,   1,   1,   0,   0,   0,   0,   0,   0,   1,   2,   3,
    4,   5,   6,   7,   8,   9,   10,  11,  255, 196, 0,   181, 17,  0,   2,   1,   2,   4,   4,
    3,   4,   7,   5,   4,   4,   0,   1,   2,   119, 0,   1,   2,   3,   17,  4,   5,   33,  49,
    6,   18,  65,  81,  7,   97,  113, 19,  34,  50,  129, 8,   20,  66,  145, 161, 177, 193, 9,
    35,  51,  82,  240, 21,  98,  114, 209, 10,  22,  36,  52,  225, 37,  241, 23,  24,  25,  26,
    38,  39,  40,  41,  42,  53,  54,  55,  56,  57,  58,  67,  68,  69,  70,  71,  72,  73,  74,
    83,  84,  85,  86,  87,  88,  89,  90,  99,  100, 101, 102, 103, 104, 105, 106, 115, 116, 117,
    118, 119, 120, 121, 122, 130, 131, 132, 133, 134, 135, 136, 137, 138, 146, 147, 148, 149, 150,
    151, 152, 153, 154, 162, 163, 164, 165, 166, 167, 168, 169, 170, 178, 179, 180, 181, 182, 183,
    184, 185, 186, 194, 195, 196, 197, 198, 199, 200, 201, 202, 210, 211, 212, 213, 214, 215, 216,
    217, 218, 226, 227, 228, 229, 230, 231, 232, 233, 234, 242, 243, 244, 245, 246, 247, 248, 249,
    250, 255, 218, 0,   12,  3,   1,   0,   2,   17,  3,   17,  0,   63,  0,   230, 126, 20,  126,
    202, 159, 234, 127, 208, 253, 63,  134, 138, 40,  175, 145, 205, 184, 159, 51,  250, 211, 253,
    225, 233, 120, 123, 198, 57,  199, 246, 21,  47,  222, 255, 0,   86,  94,  103, 255, 217,
};
static const uint8_t kPixels[] = {
    0,   4,   111, 10,  14,  121, 69,  0,   116, 78,  9,   125, 127, 6,   112, 135, 14,  120,
    198, 0,   115, 208, 9,   125, 18,  22,  129, 28,  32,  139, 87,  18,  134, 96,  27,  143,
    145, 24,  130, 153, 32,  138, 216, 17,  133, 226, 27,  143, 0,   68,  115, 9,   77,  124,
    69,  64,  118, 77,  72,  126, 126, 68,  116, 135, 77,  125, 197, 63,  116, 207, 73,  126,
    17,  85,  132, 27,  95,  142, 86,  81,  135, 95,  90,  144, 144, 86,  134, 153, 95,  143,
    215, 81,  134, 225, 91,  144, 0,   133, 106, 9,   143, 116, 68,  129, 111, 77,  138, 120,
    125, 133, 109, 134, 142, 118, 196, 128, 109, 206, 138, 119, 16,  150, 123, 26,  160, 133,
    86,  147, 129, 94,  155, 137, 143, 151, 127, 152, 160, 136, 214, 146, 127, 224, 156, 137,
    0,   195, 115, 8,   205, 125, 67,  191, 118, 76,  200, 127, 125, 196, 116, 133, 204, 124,
    197, 190, 118, 206, 199, 127, 16,  213, 133, 26,  223, 143, 85,  209, 136, 94,  218, 145,
    143, 214, 134, 151, 222, 142, 215, 208, 136, 225, 218, 146,
};
static const uint8_t kIndices[] = {
    33, 36, 76, 85, 132, 135, 186, 193, 34, 39, 85, 100, 141, 148, 207, 207,
    37, 36, 76, 81, 125, 135, 191, 202, 34, 33, 85, 100, 138, 154, 207, 205,
    39, 37, 71, 81, 127, 137, 193, 204, 36, 34, 85, 95,  141, 148, 209, 207,
    37, 36, 69, 81, 125, 135, 191, 202, 34, 33, 84, 100, 140, 148, 205, 205,
};

// Bytes already written stay in `data`. The unit picture fits in the first
// buffer, so growing it is only a backstop.
struct MemoryDest {
    jpeg_destination_mgr pub;
    uint8_t* data{};
    std::size_t size{};
    std::size_t capacity{};
};

extern "C" {
static void oa_jpeg_dest_init(j_compress_ptr info) {
    auto* dest = reinterpret_cast<MemoryDest*>(info->dest);
    dest->size = 0;
    dest->pub.next_output_byte = dest->data;
    dest->pub.free_in_buffer = dest->capacity;
}

static boolean oa_jpeg_dest_empty(j_compress_ptr info) {
    auto* dest = reinterpret_cast<MemoryDest*>(info->dest);
    const auto written = static_cast<std::size_t>(dest->pub.next_output_byte - dest->data);
    const auto bigger = dest->capacity * 2;
    auto* grown = static_cast<uint8_t*>(std::realloc(dest->data, bigger));
    if (grown == nullptr)
        return FALSE;
    dest->data = grown;
    dest->capacity = bigger;
    dest->pub.next_output_byte = dest->data + written;
    dest->pub.free_in_buffer = bigger - written;
    return TRUE;
}

static void oa_jpeg_dest_term(j_compress_ptr info) {
    auto* dest = reinterpret_cast<MemoryDest*>(info->dest);
    dest->size = static_cast<std::size_t>(dest->pub.next_output_byte - dest->data);
}
} // extern "C"

std::vector<uint8_t> encode_progressive() {
    jpeg_compress_struct info{};
    jpeg_error_mgr errors;
    info.err = jpeg_std_error(&errors);
    jpeg_create_compress(&info);

    MemoryDest dest{};
    dest.capacity = 65536;
    dest.data = static_cast<uint8_t*>(std::malloc(dest.capacity));
    if (dest.data == nullptr) {
        jpeg_destroy_compress(&info);
        return {};
    }
    dest.pub.init_destination = oa_jpeg_dest_init;
    dest.pub.empty_output_buffer = oa_jpeg_dest_empty;
    dest.pub.term_destination = oa_jpeg_dest_term;
    info.dest = &dest.pub;

    info.image_width = 8;
    info.image_height = 8;
    info.input_components = 3;
    info.in_color_space = JCS_RGB;
    jpeg_set_defaults(&info);
    jpeg_simple_progression(&info);
    jpeg_start_compress(&info, TRUE);

    uint8_t row[24];
    while (info.next_scanline < info.image_height) {
        for (int column = 0; column < 8; ++column) {
            row[static_cast<std::size_t>(column) * 3] =
                static_cast<uint8_t>(info.next_scanline * 16 + static_cast<JDIMENSION>(column));
            row[static_cast<std::size_t>(column) * 3 + 1] = 32;
            row[static_cast<std::size_t>(column) * 3 + 2] = 96;
        }
        JSAMPROW scan = row;
        jpeg_write_scanlines(&info, &scan, 1);
    }
    jpeg_finish_compress(&info);
    std::vector<uint8_t> bytes(dest.data, dest.data + dest.size);
    std::free(dest.data);
    jpeg_destroy_compress(&info);
    return bytes;
}

bool patch_sof_size(std::vector<uint8_t>& bytes, uint8_t marker, uint16_t side) {
    for (std::size_t index = 0; index + 9 < bytes.size(); ++index) {
        if (bytes[index] == 0xff && bytes[index + 1] == marker) {
            bytes[index + 5] = static_cast<uint8_t>(side >> 8);
            bytes[index + 6] = static_cast<uint8_t>(side);
            bytes[index + 7] = static_cast<uint8_t>(side >> 8);
            bytes[index + 8] = static_cast<uint8_t>(side);
            return true;
        }
    }
    return false;
}

// Peak resident set, in bytes. 0 when it cannot be read.
uint64_t resident_peak_bytes() {
#if defined(__APPLE__) || defined(__linux__)
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        return 0;
#if defined(__APPLE__)
    return static_cast<uint64_t>(usage.ru_maxrss);
#else
    return static_cast<uint64_t>(usage.ru_maxrss) * 1024ULL;
#endif
#else
    return 0;
#endif
}

void check_bytes(const std::vector<uint8_t>& got, const uint8_t* want, std::size_t size) {
    OA_CHECK(got.size() == size);
    if (got.size() == size)
        OA_CHECK(std::memcmp(got.data(), want, size) == 0);
}

/// Checks that a short row is refused and the complete rows make a readable picture.
void check_encoder() {
    const uint8_t rgb[] = {
        52, 111, 193, 4, 86, 91, 130, 177, 65, 0, 128, 255, 255, 0, 32, 6, 72, 132
    };
    OA_CHECK(!jpeg::encode(nullptr, rgb, 3, 2, 1));
#ifdef _MSC_VER
    std::FILE* file{};
    OA_CHECK(tmpfile_s(&file) == 0);
#else
    std::FILE* file = std::tmpfile();
#endif
    OA_CHECK(file != nullptr);
    if (!file)
        return;

    OA_CHECK(!jpeg::encode(file, rgb, 0, 2, 1));
    OA_CHECK(!jpeg::encode(file, rgb, 3, 0, 1));
    OA_CHECK(!jpeg::encode(file, std::span(rgb).first(17), 3, 2, 1));
    OA_CHECK(std::ftell(file) == 0);
    OA_CHECK(jpeg::encode(file, rgb, 3, 2, 1));
    OA_CHECK(std::ftell(file) == 630);
    std::rewind(file);
    uint8_t bytes[630]{};
    OA_CHECK(std::fread(bytes, 1, sizeof(bytes), file) == sizeof(bytes));
    std::rewind(file);
    const std::vector<uint8_t> strip(65501 * 3);
    OA_CHECK(jpeg::encode(file, strip, 1, 65500, 50));
    OA_CHECK(jpeg::encode(file, strip, 65500, 1, 50));
    OA_CHECK(!jpeg::encode(file, strip, 1, 65501, 50));
    OA_CHECK(!jpeg::encode(file, strip, 65501, 1, 50));
    OA_CHECK(std::fclose(file) == 0);
    const auto decoded = jpeg::decode(bytes);
    OA_CHECK(decoded.error == jpeg::Error::none);
    OA_CHECK(decoded.picture.width == 3);
    OA_CHECK(decoded.picture.height == 2);
    OA_CHECK(decoded.picture.bytes_per_row == 9);
}

int main() {
    check_encoder();

    const auto picture = jpeg::decode(kPicture);
    OA_CHECK(picture.error == jpeg::Error::none);
    OA_CHECK(std::strcmp(jpeg::error_text(picture.error), "none") == 0);
    OA_CHECK(picture.picture.width == 8);
    OA_CHECK(picture.picture.height == 8);
    OA_CHECK(picture.picture.bytes_per_row == 24);
    OA_CHECK(picture.picture.color_components == 3);
    check_bytes(picture.picture.pixels, kPixels, sizeof(kPixels));

    const auto empty = jpeg::decode({});
    OA_CHECK(empty.error == jpeg::Error::empty);
    OA_CHECK(empty.picture.pixels.empty());
    OA_CHECK(std::strcmp(jpeg::error_text(jpeg::Error::empty), "empty") == 0);

    const uint8_t junk[] = {1, 2, 3, 4};
    const auto not_jpeg = jpeg::decode(junk);
    OA_CHECK(not_jpeg.error == jpeg::Error::not_jpeg);
    OA_CHECK(not_jpeg.picture.pixels.empty());

    int diagnostics = 0;
    const jpeg::DiagnosticHooks hook{
        &diagnostics, [](void* context, const char* message) noexcept {
            ++*static_cast<int*>(context);
            OA_CHECK(std::strcmp(message, "Not a JPEG file: starts with 0x01 0x02") == 0);
        }
    };
    const auto reported = jpeg::decode(junk, {}, hook);
    OA_CHECK(reported.error == jpeg::Error::not_jpeg);
    OA_CHECK(reported.picture.pixels.empty());
    OA_CHECK(diagnostics == 1);
    OA_CHECK(jpeg::decode(kPicture, {}, hook).error == jpeg::Error::none);
    OA_CHECK(diagnostics == 1);

    const uint8_t cut_short[] = {0xff, 0xd8, 0x00, 0x00};
    const auto cut = jpeg::decode(cut_short);
    OA_CHECK(cut.error == jpeg::Error::bad);
    OA_CHECK(cut.picture.pixels.empty());

    const uint8_t short_palette[] = {1, 2, 3};
    const auto bad_palette = jpeg::decode(kPicture, short_palette);
    OA_CHECK(bad_palette.error == jpeg::Error::bad_palette);

    std::vector<uint8_t> wide(std::begin(kPicture), std::end(kPicture));
    bool patched = false;
    for (std::size_t index = 0; index + 9 < wide.size(); ++index) {
        if (wide[index] == 0xff && wide[index + 1] == 0xc0) {
            wide[index + 5] = 0x13;
            wide[index + 6] = 0x88;
            wide[index + 7] = 0x13;
            wide[index + 8] = 0x88;
            patched = true;
            break;
        }
    }
    OA_CHECK(patched);
    const auto too_large = jpeg::decode(wide);
    OA_CHECK(too_large.error == jpeg::Error::too_large);
    OA_CHECK(too_large.picture.pixels.empty());

    // A marker length past the last byte. The heap buffer is exactly 8 bytes,
    // so a skip past its end is a read off the allocation.
    const uint8_t marker_bytes[] = {0xff, 0xd8, 0xff, 0xe1, 0xea, 0x60, 0x61, 0x62};
    auto* marker = static_cast<uint8_t*>(std::malloc(sizeof(marker_bytes)));
    OA_CHECK(marker != nullptr);
    if (marker != nullptr) {
        std::memcpy(marker, marker_bytes, sizeof(marker_bytes));
        const auto skipped = jpeg::decode(std::span<const uint8_t>(marker, sizeof(marker_bytes)));
        std::free(marker);
        OA_CHECK(skipped.error == jpeg::Error::bad);
        OA_CHECK(skipped.picture.pixels.empty());
    }

    const auto truncated_size = sizeof(kPicture) * 3 / 4;
    auto* truncated = static_cast<uint8_t*>(std::malloc(truncated_size));
    OA_CHECK(truncated != nullptr);
    if (truncated != nullptr) {
        std::memcpy(truncated, kPicture, truncated_size);
        const auto short_picture =
            jpeg::decode(std::span<const uint8_t>(truncated, truncated_size));
        std::free(truncated);
        OA_CHECK(short_picture.error == jpeg::Error::bad);
        OA_CHECK(short_picture.picture.pixels.empty());
    }

    const auto progressive = encode_progressive();
    OA_CHECK(!progressive.empty());
    const auto progressive_picture = jpeg::decode(progressive);
    OA_CHECK(progressive_picture.error == jpeg::Error::none);
    OA_CHECK(progressive_picture.picture.width == 8);
    OA_CHECK(progressive_picture.picture.height == 8);

    auto huge = progressive;
    OA_CHECK(patch_sof_size(huge, 0xc2, 65500));
    // The claimed size is refused from the header. The growth is the peak
    // above whatever this process already holds, and a few megabytes covers it.
#if defined(__APPLE__) || defined(__linux__)
    const auto before = resident_peak_bytes();
    OA_CHECK(before > 0);
#endif
    const auto huge_picture = jpeg::decode(huge);
    OA_CHECK(huge_picture.error == jpeg::Error::too_large);
    OA_CHECK(huge_picture.picture.pixels.empty());
#if defined(__APPLE__) || defined(__linux__)
    const auto after = resident_peak_bytes();
    OA_CHECK(after >= before);
    OA_CHECK(after - before < 8ULL * 1024ULL * 1024ULL);
#endif

    std::vector<uint8_t> palette(768);
    for (int index = 0; index < 256; ++index) {
        palette[static_cast<std::size_t>(index) * 3] = static_cast<uint8_t>(index);
        palette[static_cast<std::size_t>(index) * 3 + 1] = 0;
        palette[static_cast<std::size_t>(index) * 3 + 2] = static_cast<uint8_t>(255 - index);
    }
    const auto quantised = jpeg::decode(kPicture, palette);
    OA_CHECK(quantised.error == jpeg::Error::none);
    OA_CHECK(quantised.picture.width == 8);
    OA_CHECK(quantised.picture.height == 8);
    OA_CHECK(quantised.picture.bytes_per_row == 8);
    OA_CHECK(quantised.picture.color_components == 3);
    check_bytes(quantised.picture.pixels, kIndices, sizeof(kIndices));

    OA_CHECK(std::strcmp(jpeg::error_text(jpeg::Error::not_jpeg), "not_jpeg") == 0);
    OA_CHECK(std::strcmp(jpeg::error_text(jpeg::Error::bad), "bad") == 0);
    OA_CHECK(std::strcmp(jpeg::error_text(jpeg::Error::too_large), "too_large") == 0);
    OA_CHECK(std::strcmp(jpeg::error_text(jpeg::Error::bad_palette), "bad_palette") == 0);
    OA_CHECK(std::strcmp(jpeg::error_text(static_cast<jpeg::Error>(99)), "bad") == 0);

    return oa::test::check_exit_status();
}
