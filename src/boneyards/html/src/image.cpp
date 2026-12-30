// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// IMG loading (PNG through the native codec, plus extension-based PCX, JPEG
// and GIF loading when enabled by PictureRules), pending-image bookkeeping
// and markup files.

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "internal.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/formats/png.hpp"
#include "oa/present/pcx.hpp"

namespace oa::boneyards::html {

using namespace detail;

namespace {

constexpr std::size_t k_notice_bytes = 1024;
// Name shown when the decoder has no file name.
constexpr const char* k_unnamed_file = "UNKNOWN (ERROR!)";
// Where a GIF's heading holds its width, and its height after it: two bytes each, low byte first.
constexpr std::size_t k_gif_size_offset = 6;

// Decoder notices name the image file they came from.
struct DecoderContext {
    const Environment* env{};
    const char* file{};
};

void forward_warning(void* user, const char* text) {
    const auto* context = static_cast<const DecoderContext*>(user);
    png_decoder_warning(*context->env, context->file, text);
}

void forward_error(void* user, const char* text) {
    const auto* context = static_cast<const DecoderContext*>(user);
    png_decoder_error(*context->env, context->file, text);
}

bool palette_starts_black(const formats::png::Info& info) {
    return info.has_palette && info.palette_entries > 0 && info.palette[0].r == 0 &&
           info.palette[0].g == 0 && info.palette[0].b == 0;
}

/// Stores the link, size overrides and file name of an image about to load.
/// `loaded` stays as it is: an image that was shown once is not asked for
/// again when its reload fails.
void prepare_image_slot(
    Document& doc, int32_t index, const char* path, int32_t width, int32_t height, const char* href
) {
    Image& image = doc.images[static_cast<std::size_t>(index)];
    claim_picture_samples(doc, image, 0, 0);
    if (href != nullptr)
        image.head.href = href;
    image.pixels.clear();
    image.pixels_16.clear();
    image.row_bytes = 0;
    image.row_pixels = 0;
    if (width > 0)
        image.width = width;
    if (height > 0)
        image.height = height;
    if (image.name != path) {
        std::memset(image.name, 0, sizeof image.name);
        std::snprintf(image.name, sizeof image.name, "%s", path);
    }
    image.name[k_image_name_bytes - 1] = '\0';
    image.raw_indices = false;
}

/// Returns the lowercase extension after the last dot, or empty when absent.
std::string picture_extension(const char* path) {
    const char* dot = std::strrchr(path, '.');
    if (dot == nullptr)
        return {};
    std::string ext;
    for (const char* c = dot + 1; *c != '\0'; ++c)
        ext.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*c))));
    return ext;
}

/// Invokes `env.missing` or ends the program naming the missing extension.
void fail_missing_reader(Document& doc, const char* extension) {
    if (doc.env.missing.fail != nullptr) {
        doc.env.missing.fail(doc.env.missing.user, extension);
        return;
    }
    std::fprintf(stderr, "markup picture reader missing for extension: %s\n", extension);
    std::abort();
}

/// Fills an image's 16-bit rows from its decoded 8-bit PNG rows.
///
/// @param[in,out] image image whose 16-bit rows are filled
/// @param info PNG info (palette) of the decoded picture
/// @param header PNG header (colour type) of the decoded picture
void populate_png_pixels_16(
    Image& image, const formats::png::Info& info, const formats::png::Header& header
) {
    const int32_t w = image.source_width;
    const int32_t h = image.source_height;
    image.row_pixels = w;
    image.pixels_16.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
    for (int32_t row = 0; row < h; ++row) {
        const uint8_t* src = image.pixels.data() + static_cast<std::size_t>(row) *
                                                       static_cast<std::size_t>(image.row_bytes);
        uint16_t* dst =
            image.pixels_16.data() + static_cast<std::size_t>(row) * static_cast<std::size_t>(w);
        for (int32_t col = 0; col < w; ++col) {
            if (header.color_type == formats::png::ColorType::palette) {
                const uint8_t idx = src[col];
                if (info.has_palette && idx < info.palette_entries) {
                    const auto& c = info.palette[idx];
                    dst[col] = pack_rgb555(c.r, c.g, c.b);
                } else {
                    dst[col] = pack_rgb555(idx, idx, idx);
                }
            } else if (
                header.color_type == formats::png::ColorType::rgb ||
                header.color_type == formats::png::ColorType::rgb_alpha
            ) {
                const int32_t channels =
                    header.color_type == formats::png::ColorType::rgb_alpha ? 4 : 3;
                const int32_t off = col * channels;
                dst[col] = pack_rgb555(src[off], src[off + 1], src[off + 2]);
            } else {
                const int32_t channels =
                    header.color_type == formats::png::ColorType::grey_alpha ? 2 : 1;
                const uint8_t grey = src[col * channels];
                dst[col] = pack_rgb555(grey, grey, grey);
            }
        }
    }
}

/// Tells whether a picture of a size may be shown on a page beside those it has.
///
/// @param doc document whose rules hold the size limit; the picture's own
///     earlier share is given back already (prepare_image_slot)
/// @param width picture width in pixels
/// @param height picture height in pixels
/// @return false when take_picture_size would refuse it
bool picture_fits(const Document& doc, int64_t width, int64_t height) {
    return width <= doc.env.pictures.max_side && height <= doc.env.pictures.max_side &&
           width * height <= k_max_picture_samples - doc.picture_samples;
}

/// Records a picture's size, which is also the displayed size the
/// page gave none of.
///
/// @param[in,out] doc document whose rules hold the size limit
/// @param[in,out] image image taking the size
/// @param width picture width in pixels
/// @param height picture height in pixels
/// @return false when a side is over `pictures.max_side` or the page's
///     pictures would pass k_max_picture_samples, so the picture is not shown
bool take_picture_size(Document& doc, Image& image, int64_t width, int64_t height) {
    image.source_width = static_cast<int32_t>(width);
    image.source_height = static_cast<int32_t>(height);
    if (image.width < 1)
        image.width = image.source_width;
    if (image.height < 1)
        image.height = image.source_height;
    return width <= doc.env.pictures.max_side && height <= doc.env.pictures.max_side &&
           claim_picture_samples(doc, image, width, height);
}

/// Decodes PNG bytes already read from `env.files` into `doc.images[index]`.
bool decode_png_bytes(Document& doc, int32_t index, const std::vector<uint8_t>& bytes) {
    if (!formats::png::has_signature(bytes))
        return false;
    Image& image = doc.images[static_cast<std::size_t>(index)];
    DecoderContext context{&doc.env, image.name};
    const formats::png::Messages messages{&context, forward_warning, forward_error};
    formats::png::Info info;
    if (!formats::png::read_info(bytes, messages, &info))
        return true;
    const formats::png::Header header = formats::png::header_of(info, messages);
    if (!take_picture_size(doc, image, header.width, header.height))
        return true;
    image.raw_indices = palette_starts_black(info);
    constexpr formats::png::Transforms k_transforms{true, true};
    const std::size_t row_bytes = formats::png::row_bytes(header, k_transforms);
    image.row_bytes = static_cast<int32_t>(row_bytes);
    image.pixels.assign(row_bytes * header.height, 0);
    if (formats::png::read_image(bytes, info, k_transforms, messages, image.pixels) !=
        formats::png::Progress::none) {
        image.loaded = true;
    }
    if (doc.env.pictures.game_render)
        populate_png_pixels_16(image, info, header);
    return true;
}

/// Decodes PCX bytes into `doc.images[index]`.
bool decode_pcx_bytes(Document& doc, int32_t index, const std::vector<uint8_t>& bytes) {
    Image& image = doc.images[static_cast<std::size_t>(index)];
    int32_t width = 0;
    int32_t height = 0;
    if (!present::pcx_picture_size(bytes, width, height))
        return true;
    if (!picture_fits(doc, width, height)) {
        (void)take_picture_size(doc, image, width, height);
        return true;
    }
    present::MemoryReader reader;
    reader.data = bytes;
    present::ByteStream stream = present::memory_reader_stream(reader);
    present::PcxImage picture;
    if (present::load_pcx_image(stream, picture) != present::PcxStatus::ok)
        return true;
    if (!take_picture_size(doc, image, picture.width, picture.height))
        return true;
    image.row_pixels = picture.width;
    image.pixels_16.reserve(picture.pixels.size());
    for (const uint8_t pixel : picture.pixels) {
        const uint8_t* color = &picture.color_map[pixel * 3];
        image.pixels_16.push_back(pack_rgb555(color[0], color[1], color[2]));
    }
    image.loaded = true;
    return true;
}

/// Decodes GIF bytes through the product's `env.gif` hook, keeping its 16-bit
/// samples directly without any palette conversion.
bool decode_gif_bytes(Document& doc, int32_t index, const std::vector<uint8_t>& bytes) {
    if (doc.env.gif.read == nullptr) {
        fail_missing_reader(doc, "gif");
        return true;
    }
    Image& image = doc.images[static_cast<std::size_t>(index)];
    // Every picture of the file is drawn on a screen of the size its heading gives.
    if (bytes.size() >= k_gif_size_offset + 4) {
        const auto side = [&bytes](std::size_t at) {
            return static_cast<int32_t>(bytes[at] | (bytes[at + 1] << 8));
        };
        const int32_t width = side(k_gif_size_offset);
        const int32_t height = side(k_gif_size_offset + 2);
        if (!picture_fits(doc, width, height)) {
            (void)take_picture_size(doc, image, width, height);
            return true;
        }
    }
    GifPicture picture;
    if (!doc.env.gif.read(doc.env.gif.user, bytes, &picture))
        return true;
    if (!take_picture_size(doc, image, picture.width, picture.height))
        return true;
    image.row_pixels = picture.row_pixels > 0 ? picture.row_pixels : picture.width;
    image.pixels_16 = std::move(picture.pixels);
    image.loaded = picture.loaded;
    return true;
}

/// Decodes JPEG bytes into `doc.images[index]`.
bool decode_jpeg_bytes(Document& doc, int32_t index, const std::vector<uint8_t>& bytes) {
    const auto decoded = formats::jpeg::decode_within(
        bytes,
        {static_cast<uint32_t>(std::max(doc.env.pictures.max_side, 0)),
         static_cast<uint64_t>(k_max_picture_samples - doc.picture_samples)}
    );
    const auto& picture = decoded.picture;
    // A picture refused for its size alone comes back with that size.
    if (decoded.error != formats::jpeg::Error::none && picture.width == 0)
        return true;
    Image& image = doc.images[static_cast<std::size_t>(index)];
    if (!take_picture_size(doc, image, picture.width, picture.height) || picture.pixels.empty())
        return true;
    const std::size_t width = picture.width;
    image.row_pixels = image.source_width;
    image.pixels_16.resize(width * picture.height);
    for (std::size_t row = 0; row < picture.height; ++row) {
        const uint8_t* source = picture.pixels.data() + row * picture.bytes_per_row;
        uint16_t* target = image.pixels_16.data() + row * width;
        for (std::size_t column = 0; column < width; ++column) {
            const uint8_t* sample = source + column * picture.color_components;
            target[column] = picture.color_components == 3
                                 ? pack_rgb555(sample[0], sample[1], sample[2])
                                 : pack_rgb555(sample[0], sample[0], sample[0]);
        }
    }
    image.loaded = true;
    return true;
}

struct PictureDispatchContext {
    Document* doc{};
    int32_t slot{};
    const std::vector<uint8_t>* bytes{};
    // Set by the PNG handler, the one reader whose decode can fail: it tells
    // a failed PNG from an extension nobody handled.
    bool recognized{};
    bool ok{};
};

int32_t dispatch_alloc_slot(void* user) {
    return static_cast<PictureDispatchContext*>(user)->slot;
}

int32_t
dispatch_load_gaf(void* user, const char* /*path*/, const char* /*seq*/, int32_t /*frame*/) {
    auto* ctx = static_cast<PictureDispatchContext*>(user);
    fail_missing_reader(*ctx->doc, "gaf");
    ctx->ok = true;
    return ctx->slot;
}

bool dispatch_load_tsf(
    void* user, const char* /*path*/, const char* /*seq*/, int32_t /*frame*/, int32_t /*slot*/
) {
    auto* ctx = static_cast<PictureDispatchContext*>(user);
    fail_missing_reader(*ctx->doc, "tsf");
    ctx->ok = true;
    return true;
}

bool dispatch_load_pcx(void* user, const char* /*path*/, int32_t slot) {
    auto* ctx = static_cast<PictureDispatchContext*>(user);
    ctx->ok = decode_pcx_bytes(*ctx->doc, slot, *ctx->bytes);
    return ctx->ok;
}

bool dispatch_load_png(void* user, const char* /*path*/, int32_t slot, int32_t /*key_index*/) {
    auto* ctx = static_cast<PictureDispatchContext*>(user);
    ctx->recognized = true;
    ctx->ok = decode_png_bytes(*ctx->doc, slot, *ctx->bytes);
    return ctx->ok;
}

bool dispatch_load_jpg(void* user, const char* /*path*/, int32_t slot) {
    auto* ctx = static_cast<PictureDispatchContext*>(user);
    ctx->ok = decode_jpeg_bytes(*ctx->doc, slot, *ctx->bytes);
    return ctx->ok;
}

} // namespace

void png_decoder_warning(const Environment& env, const char* file, const char* text) {
    if (env.notices.show == nullptr)
        return;
    char notice[k_notice_bytes];
    std::snprintf(
        notice,
        sizeof notice,
        "%s: libpng warning: %s\n",
        file != nullptr ? file : k_unnamed_file,
        text
    );
    env.notices.show(env.notices.user, k_png_notice_title, notice);
}

void png_decoder_error(const Environment& env, const char* file, const char* text) {
    png_decoder_warning(env, file, text);
}

bool image_load_png(
    Document& doc, int32_t index, const char* path, int32_t width, int32_t height, const char* href
) {
    if (path == nullptr)
        return true;
    prepare_image_slot(doc, index, path, width, height, href);
    std::vector<uint8_t> bytes;
    if (doc.env.files.read == nullptr ||
        !doc.env.files.read(
            doc.env.files.user, doc.images[static_cast<std::size_t>(index)].name, &bytes
        ))
        return false;
    return decode_png_bytes(doc, index, bytes);
}

bool image_load_picture(
    Document& doc, int32_t index, const char* path, int32_t width, int32_t height, const char* href
) {
    if (path == nullptr)
        return true;
    if (!doc.env.pictures.by_extension)
        return image_load_png(doc, index, path, width, height, href);
    prepare_image_slot(doc, index, path, width, height, href);
    std::vector<uint8_t> bytes;
    if (doc.env.files.read == nullptr ||
        !doc.env.files.read(
            doc.env.files.user, doc.images[static_cast<std::size_t>(index)].name, &bytes
        ))
        return false;
    const std::string ext = picture_extension(doc.images[static_cast<std::size_t>(index)].name);
    if (ext == "gif")
        return decode_gif_bytes(doc, index, bytes);

    PictureDispatchContext ctx{&doc, index, &bytes, false, false};
    const SurfaceExtensionHandlers handlers{
        &ctx,
        dispatch_alloc_slot,
        dispatch_load_gaf,
        dispatch_load_tsf,
        dispatch_load_pcx,
        dispatch_load_png,
        dispatch_load_jpg
    };
    const int32_t slot = boneyards_load_surface_by_extension(
        doc.images[static_cast<std::size_t>(index)].name, "", 0, handlers
    );
    if (ctx.recognized || slot != -1)
        return ctx.ok;
    fail_missing_reader(doc, ext.c_str());
    return true;
}

bool document_pending_images(const Document& doc, std::vector<const char*>* names) {
    names->clear();
    for (const Image& image : doc.images)
        if (!image.loaded)
            names->push_back(image.name);
    return !names->empty();
}

void document_reload_image(Document& doc, const char* name, const char* path) {
    for (std::size_t i = 0; i < doc.images.size(); ++i) {
        if (std::strcmp(doc.images[i].name, name) != 0)
            continue;
        if (doc.images[i].game_picture) {
            Image& image = doc.images[i];
            const std::string kind = image.game.kind;
            const std::string param = image.game.param;
            html_prepare_game_image(
                image.game,
                kind.c_str(),
                image.width,
                image.height,
                param.c_str(),
                doc.env.game_images.user,
                doc.env.game_images.fill,
                nullptr
            );
            image.source_width = image.game.source_width;
            image.source_height = image.game.source_height;
            image.loaded =
                image.game.ready && image.game.callback != nullptr && !image.game.bitmap.empty();
        } else {
            image_load_picture(doc, static_cast<int32_t>(i), path, 0, 0, nullptr);
        }
    }
}

bool document_load_file(Document& doc, const char* path) {
    std::vector<uint8_t> bytes;
    if (doc.env.files.read == nullptr || !doc.env.files.read(doc.env.files.user, path, &bytes))
        return false;
    // Like 3.1c, the text ends at the file's first NUL.
    const auto* text = reinterpret_cast<const char*>(bytes.data());
    const std::size_t length = strnlen(text, bytes.size());
    return document_load(doc, std::string_view(text, length));
}

} // namespace oa::boneyards::html
