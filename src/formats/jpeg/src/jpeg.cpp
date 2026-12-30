// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// JPEG pictures for Kingdoms terrain and the pictures of units and weapons.
// Drawn with the fast integer transform, plain upsampling and no block
// smoothing. A 256-colour map, when one is given, is applied with
// Floyd-Steinberg dithering.

#include "oa/formats/jpeg.hpp"

#include <csetjmp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

extern "C" {
#include "jerror.h"
#include "jpeglib.h"
}

namespace oa::formats::jpeg {
namespace {

// How many times a picture may start again at its first byte. A whole file
// is consumed before that. Past this a truncated file is refused.
constexpr int kMaxSourceRewinds = 4;

constexpr std::size_t kPaletteColours = 256;
constexpr std::size_t kPaletteBytes = kPaletteColours * 3;

struct ErrorState {
    jpeg_error_mgr pub;
    jmp_buf jump;
    volatile int code{};
    DiagnosticHooks diagnostic{};
};

struct MemorySource {
    jpeg_source_mgr pub;
    const JOCTET* start{};
    std::size_t length{};
    int rewinds{};
};

extern "C" {
static void oa_jpeg_message(j_common_ptr info) {
    char message[JMSG_LENGTH_MAX];
    (*info->err->format_message)(info, message);
    const auto& diagnostic = reinterpret_cast<ErrorState*>(info->err)->diagnostic;
    if (diagnostic.write)
        diagnostic.write(diagnostic.context, message);
}

static void oa_jpeg_refuse(j_common_ptr info) {
    auto* state = reinterpret_cast<ErrorState*>(info->err);
    state->code = state->pub.msg_code;
    (*info->err->output_message)(info);
    longjmp(state->jump, 1);
}

static void oa_jpeg_source_init(j_decompress_ptr) {
}

static boolean oa_jpeg_source_fill(j_decompress_ptr info) {
    auto* source = reinterpret_cast<MemorySource*>(info->src);
    if (source->rewinds >= kMaxSourceRewinds)
        ERREXIT(info, JERR_INPUT_EOF);
    source->rewinds += 1;
    source->pub.next_input_byte = source->start;
    source->pub.bytes_in_buffer = source->length;
    return TRUE;
}

static void oa_jpeg_source_skip(j_decompress_ptr info, long count) {
    auto* source = reinterpret_cast<MemorySource*>(info->src);
    // The whole file is already in the buffer. A skip past what remains is a
    // marker that claims more bytes than the file holds. The cursor stops at
    // the end of that buffer, and the picture is refused, so nothing is read
    // past the caller's last byte.
    if (count <= 0)
        return;
    const auto left = source->pub.bytes_in_buffer;
    const auto step = static_cast<std::size_t>(count);
    if (step > left) {
        source->pub.next_input_byte += left;
        source->pub.bytes_in_buffer = 0;
        ERREXIT(info, JERR_INPUT_EOF);
    }
    source->pub.next_input_byte += step;
    source->pub.bytes_in_buffer = left - step;
}

static void oa_jpeg_source_term(j_decompress_ptr) {
}
} // extern "C"

void install_source(j_decompress_ptr info, MemorySource* source, std::span<const uint8_t> bytes) {
    source->start = bytes.data();
    source->length = bytes.size();
    source->rewinds = 0;
    source->pub.next_input_byte = source->start;
    source->pub.bytes_in_buffer = source->length;
    source->pub.init_source = oa_jpeg_source_init;
    source->pub.fill_input_buffer = oa_jpeg_source_fill;
    source->pub.skip_input_data = oa_jpeg_source_skip;
    source->pub.resync_to_restart = jpeg_resync_to_restart;
    source->pub.term_source = oa_jpeg_source_term;
    info->src = &source->pub;
}

Error error_from_code(int code) {
    switch (code) {
    case JERR_NO_SOI:
    case JERR_NO_IMAGE:
        return Error::not_jpeg;
    case JERR_IMAGE_TOO_BIG:
    case JERR_WIDTH_OVERFLOW:
        return Error::too_large;
    default:
        return Error::bad;
    }
}

bool within_limits(uint32_t width, uint32_t height, int components, std::size_t bytes) {
    if (width > max_dimension || height > max_dimension)
        return false;
    if (static_cast<uint32_t>(components) > max_components)
        return false;
    if (bytes > max_pixel_bytes)
        return false;
    return true;
}

struct Raw {
    Error error = Error::bad;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t bytes_per_row = 0;
    uint32_t color_components = 0;
    uint8_t* pixels = nullptr;
    std::size_t size = 0;
};

void release(jpeg_decompress_struct* info, uint8_t* pixels) {
    std::free(pixels);
    if (info != nullptr) {
        jpeg_destroy_decompress(info);
        std::free(info);
    }
}

Raw draw(
    std::span<const uint8_t> bytes,
    std::span<const uint8_t> palette,
    DiagnosticHooks diagnostic,
    Limits limits
) {
    Raw raw;
    // The library returns errors by longjmp. The decompress record and the
    // colour planes live for the whole call, including that jump.
    auto* info =
        static_cast<jpeg_decompress_struct*>(std::calloc(1, sizeof(jpeg_decompress_struct)));
    if (info == nullptr) {
        raw.error = Error::too_large;
        return raw;
    }
    ErrorState errors{};
    info->err = jpeg_std_error(&errors.pub);
    errors.pub.error_exit = oa_jpeg_refuse;
    errors.pub.output_message = oa_jpeg_message;
    errors.diagnostic = diagnostic;

    JSAMPLE red[kPaletteColours];
    JSAMPLE green[kPaletteColours];
    JSAMPLE blue[kPaletteColours];
    JSAMPROW planes[3] = {red, green, blue};
    MemorySource source{};
    // The pointer itself has to survive longjmp. A pointer to volatile bytes
    // is an ordinary local, and the branch after the jump would not see it.
    uint8_t* volatile pixels = nullptr;

    // Visual Studio warns about every setjmp in C++. Nothing live across the
    // jump has a destructor: the records, the planes and the pointers are plain.
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4611)
#endif
    if (setjmp(errors.jump) != 0) {
        raw.error = error_from_code(errors.code);
        release(info, pixels);
        return raw;
    }
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

    jpeg_create_decompress(info);
    install_source(info, &source, bytes);
    jpeg_read_header(info, TRUE);

    // Refused before jpeg_start_decompress, which stores coefficients for the
    // whole picture. A progressive picture inside the limit may use about
    // 200 MB of that storage while it is drawn.
    if (info->image_width == 0 || info->image_height == 0 || info->num_components <= 0) {
        release(info, nullptr);
        raw.error = Error::bad;
        return raw;
    }
    if (info->image_width > max_dimension || info->image_height > max_dimension ||
        info->num_components > static_cast<int>(max_components)) {
        release(info, nullptr);
        raw.error = Error::too_large;
        return raw;
    }
    if (info->image_width > limits.side || info->image_height > limits.side ||
        static_cast<uint64_t>(info->image_width) * info->image_height > limits.pixels) {
        raw.error = Error::too_large;
        raw.width = info->image_width;
        raw.height = info->image_height;
        release(info, nullptr);
        return raw;
    }

    if (palette.size() == kPaletteBytes) {
        for (std::size_t index = 0; index < kPaletteColours; ++index) {
            red[index] = palette[index * 3];
            green[index] = palette[index * 3 + 1];
            blue[index] = palette[index * 3 + 2];
        }
        info->quantize_colors = TRUE;
        info->dither_mode = JDITHER_FS;
        info->desired_number_of_colors = static_cast<int>(kPaletteColours);
        info->actual_number_of_colors = static_cast<int>(kPaletteColours);
        info->colormap = planes;
    }

    info->dct_method = JDCT_IFAST;
    info->do_fancy_upsampling = FALSE;
    info->do_block_smoothing = FALSE;
    jpeg_start_decompress(info);

    const auto width = info->image_width;
    const auto height = info->image_height;
    const auto out_width = info->output_width;
    const auto out_height = info->output_height;
    const auto components = info->output_components;
    const auto color_components = info->out_color_components;
    if (width == 0 || height == 0 || out_width != width || out_height != height ||
        components <= 0 || color_components <= 0) {
        release(info, nullptr);
        raw.error = Error::bad;
        return raw;
    }
    if (width > UINT32_MAX / static_cast<uint32_t>(components)) {
        release(info, nullptr);
        raw.error = Error::too_large;
        return raw;
    }
    const auto bytes_per_row = static_cast<uint32_t>(components) * out_width;
    if (bytes_per_row > SIZE_MAX / height) {
        release(info, nullptr);
        raw.error = Error::too_large;
        return raw;
    }
    const auto size = static_cast<std::size_t>(height) * bytes_per_row;
    if (!within_limits(width, height, components, size)) {
        release(info, nullptr);
        raw.error = Error::too_large;
        return raw;
    }

    pixels = static_cast<uint8_t*>(std::calloc(size, 1));
    if (pixels == nullptr) {
        release(info, nullptr);
        raw.error = Error::too_large;
        return raw;
    }

    while (info->output_scanline < info->output_height) {
        const auto row_index = info->output_scanline;
        JSAMPROW row = pixels + static_cast<std::size_t>(row_index) * bytes_per_row;
        const auto read = jpeg_read_scanlines(info, &row, 1);
        if (read != 1 || info->output_scanline == row_index) {
            release(info, pixels);
            pixels = nullptr;
            raw.error = Error::bad;
            return raw;
        }
    }

    jpeg_finish_decompress(info);
    jpeg_destroy_decompress(info);
    std::free(info);

    raw.error = Error::none;
    raw.width = width;
    raw.height = height;
    raw.bytes_per_row = bytes_per_row;
    raw.color_components = static_cast<uint32_t>(color_components);
    raw.pixels = pixels;
    raw.size = size;
    pixels = nullptr;
    return raw;
}

/// Writes RGB rows with the compressor record owned by the caller across a jump.
bool write_rows(
    jpeg_compress_struct& info,
    std::FILE* file,
    std::span<const uint8_t> rgb,
    uint32_t width,
    uint32_t height,
    int quality
) noexcept {
    ErrorState errors{};
    info.err = jpeg_std_error(&errors.pub);
    errors.pub.error_exit = oa_jpeg_refuse;
    // As in the decoder: nothing live across the jump has a destructor.
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4611)
#endif
    if (setjmp(errors.jump) != 0) {
        jpeg_destroy_compress(&info);
        return false;
    }
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

    jpeg_create_compress(&info);
    jpeg_stdio_dest(&info, file);
    info.image_width = width;
    info.image_height = height;
    info.input_components = 3;
    info.in_color_space = JCS_RGB;
    jpeg_set_defaults(&info);
    jpeg_set_quality(&info, quality, TRUE);
    jpeg_start_compress(&info, TRUE);
    const auto stride = static_cast<std::size_t>(width) * 3;
    while (info.next_scanline < info.image_height) {
        // The library takes a mutable row pointer even for read-only input.
        JSAMPROW row = const_cast<JSAMPROW>(rgb.data() + info.next_scanline * stride);
        if (jpeg_write_scanlines(&info, &row, 1) != 1) {
            jpeg_destroy_compress(&info);
            return false;
        }
    }
    jpeg_finish_compress(&info);
    jpeg_destroy_compress(&info);
    return true;
}

/// Draws a picture and gives it the vector its caller keeps.
Decoded finished(
    std::span<const uint8_t> bytes,
    std::span<const uint8_t> palette,
    DiagnosticHooks diagnostic,
    Limits limits
) {
    if (bytes.empty())
        return {Error::empty, {}};
    if (!palette.empty() && palette.size() != kPaletteBytes)
        return {Error::bad_palette, {}};

    Raw raw = draw(bytes, palette, diagnostic, limits);
    Decoded decoded;
    decoded.error = raw.error;
    decoded.picture.width = raw.width;
    decoded.picture.height = raw.height;
    if (raw.error != Error::none || raw.pixels == nullptr) {
        std::free(raw.pixels);
        return decoded;
    }
    decoded.picture.bytes_per_row = raw.bytes_per_row;
    decoded.picture.color_components = raw.color_components;
    try {
        decoded.picture.pixels.assign(raw.pixels, raw.pixels + raw.size);
    } catch (const std::bad_alloc&) {
        std::free(raw.pixels);
        return {Error::too_large, {}};
    }
    std::free(raw.pixels);
    return decoded;
}

} // namespace

Decoded decode(
    std::span<const uint8_t> bytes, std::span<const uint8_t> palette, DiagnosticHooks diagnostic
) {
    return finished(bytes, palette, diagnostic, {});
}

Decoded decode_within(std::span<const uint8_t> bytes, Limits limits) {
    return finished(bytes, {}, {}, limits);
}

bool encode(
    std::FILE* file, std::span<const uint8_t> rgb, uint32_t width, uint32_t height, int quality
) noexcept {
    if (!file || !width || !height || width > JPEG_MAX_DIMENSION || height > JPEG_MAX_DIMENSION ||
        static_cast<uint64_t>(width) * height * 3 > rgb.size())
        return false;
    jpeg_compress_struct info{};
    return write_rows(info, file, rgb, width, height, quality);
}

const char* error_text(Error error) noexcept {
    switch (error) {
    case Error::none:
        return "none";
    case Error::empty:
        return "empty";
    case Error::not_jpeg:
        return "not_jpeg";
    case Error::bad:
        return "bad";
    case Error::too_large:
        return "too_large";
    case Error::bad_palette:
        return "bad_palette";
    }
    return "bad";
}

} // namespace oa::formats::jpeg
