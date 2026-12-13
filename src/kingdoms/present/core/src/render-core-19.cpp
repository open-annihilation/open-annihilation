// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture files and the interface's image cache.
#include "oa/kingdoms/present/core.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <new>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_19() noexcept {
    return {};
}

uint16_t picture_sample(uint8_t red, uint8_t green, uint8_t blue, bool opaque) noexcept {
    return opaque ? palette::pack_opaque(red, green, blue) : palette::pack_sample(red, green, blue);
}

namespace {

/// Stores one RGB picture with independently pitched source and destination.
void pack_rows(
    const uint8_t* rgb,
    int32_t width,
    int32_t height,
    std::size_t row_bytes,
    uint16_t* pixels,
    int32_t stride,
    bool opaque
) noexcept {
    for (int32_t y = 0; y < height; ++y) {
        const uint8_t* in = rgb + static_cast<std::size_t>(y) * row_bytes;
        uint16_t* out = pixels + static_cast<std::ptrdiff_t>(y) * stride;
        for (int32_t x = 0; x < width; ++x, in += 3)
            out[x] = picture_sample(in[0], in[1], in[2], opaque);
    }
}

} // namespace

void store_picture(
    const uint8_t* rgb,
    int32_t width,
    int32_t height,
    int32_t row_bytes,
    surface::Frame& picture,
    bool opaque
) noexcept {
    if (picture.width() != width || picture.height() != height) {
        std::fprintf(
            stderr,
            "a picture of %d by %d cannot be stored in a frame of %d by %d\n",
            static_cast<int>(width),
            static_cast<int>(height),
            static_cast<int>(picture.width()),
            static_cast<int>(picture.height())
        );
        std::fflush(stderr);
        std::abort();
    }
    pack_rows(
        rgb,
        width,
        height,
        static_cast<std::size_t>(row_bytes),
        picture.pixels(),
        picture.stride(),
        opaque
    );
}

oa_ref32 ImageBuffers::allocate(std::size_t size) {
    Block block{std::make_unique<uint8_t[]>(size), size};
    const auto slot =
        std::find_if(blocks_.begin(), blocks_.end(), [](const Block& b) { return !b.data; });
    const auto index = static_cast<std::size_t>(slot - blocks_.begin());
    if (slot == blocks_.end()) {
        if (index == UINT32_MAX)
            throw std::bad_alloc{};
        blocks_.push_back(std::move(block));
    } else {
        *slot = std::move(block);
    }
    return static_cast<oa_ref32>(index + 1);
}

void ImageBuffers::release(oa_ref32 block) {
    if (block)
        blocks_.at(block - 1) = {};
}

std::span<uint8_t> ImageBuffers::bytes(oa_ref32 block) const {
    const auto& entry = blocks_.at(block - 1);
    return {entry.data.get(), entry.size};
}

namespace {

/// Reserves space for the share count and the terminator even when rounding
/// the capacity up to the next block would overflow a 32-bit size.
constexpr uint32_t name_capacity(std::size_t length) {
    constexpr uint32_t capacity_mask = 31;
    constexpr uint32_t max_length = UINT32_MAX - 2;
    if (length > max_length)
        return 0;
    const auto count = static_cast<uint32_t>(length);
    const auto rounded = count | capacity_mask;
    return rounded == UINT32_MAX ? count : rounded;
}

static_assert(name_capacity(0xfffffffd) == 0xfffffffd);
static_assert(name_capacity(0xfffffffe) == 0);

} // namespace

KingdomsStringObject ImageBuffers::name(std::string_view path) {
    KingdomsStringObject name{};
    if (!path.empty()) {
        name.capacity = name_capacity(path.size());
        if (!name.capacity)
            throw std::bad_alloc{};
        name.length = static_cast<uint32_t>(path.size());
        name.characters = allocate(name.capacity + 2);
        std::memcpy(bytes(name.characters).data() + 1, path.data(), path.size());
    }
    return name;
}

namespace {

/// Returns a NUL-terminated file name after its share count.
const char* text(const ImageBuffers& buffers, oa_ref32 name) {
    return name ? reinterpret_cast<const char*>(buffers.bytes(name).data() + 1) : "";
}

/// Tests whether a path has another owner. A frozen path is private.
bool shared(uint8_t count) {
    return count != 0 && count != 0xff;
}

/// Drops one counted string, preserving the other owners' bytes.
void release_name(ImageBuffers& buffers, oa_ref32 name) {
    if (name) {
        auto& count = buffers.bytes(name).front();
        if (shared(count))
            --count;
        else
            buffers.release(name);
    }
}

/// Sets the character reference, length and capacity without disturbing the allocator.
void set_name(KingdomsPictureFile& file, KingdomsStringObject name) {
    file.text = name.characters;
    file.cleared_after_text = static_cast<int32_t>(name.length);
    file.cleared_tail = static_cast<int32_t>(name.capacity);
}

using OpenPicture = std::unique_ptr<ResourceFile, decltype(&AssetStore::close)>;

/// Reads a complete picture, rejecting a short read.
std::vector<uint8_t> read_picture(ResourceFile* file) {
    if (!file)
        return {};
    const uint32_t length = AssetStore::length(file);
    if (!length)
        return {};
    std::vector<uint8_t> bytes(length);
    const auto got = AssetStore::read(file, bytes);
    if (!std::cmp_equal(got, length))
        return {};
    return bytes;
}

/// Releases the argument after the file and all temporary picture buffers.
struct PathOwner {
    ImageBuffers& buffers;
    oa_ref32 path{};

    ~PathOwner() { release_name(buffers, path); }
};

} // namespace

oa_ref32 JPGFile::pixels() const noexcept {
    return samples;
}

int32_t JPGFile::width() const noexcept {
    return columns;
}

int32_t JPGFile::height() const noexcept {
    return rows;
}

JPGFile* JPGFile::clear(ImageBuffers& buffers) {
    buffers.release(samples);
    if (file.text && shared(buffers.bytes(file.text).front())) {
        const char* previous = text(buffers, file.text);
        release_name(buffers, file.text);
        set_name(file, buffers.name(previous));
    }
    if (file.cleared_after_text) {
        file.cleared_after_text = 0;
        buffers.bytes(file.text)[1] = 0;
    }
    samples = 0;
    columns = 0;
    rows = 0;
    return this;
}

void JPGFile::destroy(ImageBuffers& buffers, oa_ref32 jpg_calls, oa_ref32 file_calls) {
    file.calls = jpg_calls;
    clear(buffers);
    release_name(buffers, file.text);
    set_name(file, {});
    file.calls = file_calls;
}

int32_t JPGFile::load(
    ImageBuffers& buffers,
    const AssetStore& assets,
    KingdomsStringObject path,
    formats::jpeg::DiagnosticHooks diagnostic
) {
    const PathOwner owner{buffers, path.characters};
    clear(buffers);
    OpenPicture file_handle(assets.open(text(buffers, path.characters)), AssetStore::close);
    const auto bytes = read_picture(file_handle.get());
    file_handle.reset();
    if (bytes.empty())
        return 0;
    const auto decoded = formats::jpeg::decode(bytes, {}, diagnostic);
    const auto& rgb = decoded.picture;
    if (rgb.color_components != 3)
        return 0;
    samples = buffers.allocate(rgb.width * rgb.height * sizeof(uint16_t));
    const auto w = static_cast<int32_t>(rgb.width);
    const auto h = static_cast<int32_t>(rgb.height);
    pack_rows(
        rgb.pixels.data(),
        w,
        h,
        rgb.bytes_per_row,
        reinterpret_cast<uint16_t*>(buffers.bytes(samples).data()),
        w,
        true
    );
    columns = w;
    rows = h;
    return 1;
}

namespace {
/// The cached plane reserves a full word even though each sample takes two bytes.
constexpr std::size_t cached_pixel_bytes = 4;
} // namespace

uint8_t pngfile::read_image(
    ImageBuffers& buffers,
    const AssetStore& assets,
    KingdomsStringObject path,
    formats::png::Messages messages
) {
    namespace png = formats::png;
    const PathOwner owner{buffers, path.characters};
    buffers.release(image.owned_first);
    image.owned_first = 0;
    buffers.release(image.owned_second);
    image.owned_second = 0;
    height = 0;
    width = 0;
    auto& file = image.file;
    release_name(buffers, file.text);
    if (path.length && buffers.bytes(path.characters).front() <= 0xfd) {
        set_name(file, path);
        ++buffers.bytes(file.text).front();
    } else {
        set_name(file, buffers.name({text(buffers, path.characters), path.length}));
    }

    OpenPicture handle(assets.open(text(buffers, file.text)), AssetStore::close);
    const auto bytes = read_picture(handle.get());
    png::Info info{};
    if (!png::has_signature(bytes) || !png::read_info(bytes, messages, &info))
        return 0;
    const auto header = png::header_of(info, messages);
    width = header.width;
    height = header.height;
    if (header.bit_depth != 8)
        return 0;
    if (header.color_type == png::ColorType::palette) {
        if (info.has_palette && info.palette_entries == std::size(palette)) {
            for (std::size_t i = 0; i < std::size(palette); ++i) {
                const auto& colour = info.palette[i];
                palette[i] = {colour.r, colour.g, colour.b, 0};
            }
        }
    } else if (header.color_type != png::ColorType::rgb) {
        return 0;
    }
    const auto count = static_cast<uint64_t>(width) * height;
    if (count > UINT32_MAX / cached_pixel_bytes)
        return 0;
    const auto stride = png::row_bytes(header, {});
    const auto size = stride * height;
    image.owned_first = buffers.allocate(size);
    const auto rows = buffers.bytes(image.owned_first);
    const auto progress = png::read_image(bytes, info, {}, messages, rows);
    if (progress == png::Progress::none)
        return 0;
    if (header.color_type == png::ColorType::rgb) {
        image.owned_second = buffers.allocate(static_cast<std::size_t>(count) * sizeof(uint16_t));
        auto* out = reinterpret_cast<uint16_t*>(buffers.bytes(image.owned_second).data());
        const auto w = static_cast<int32_t>(width);
        pack_rows(rows.data(), w, static_cast<int32_t>(height), stride, out, w, false);
        buffers.release(image.owned_first);
        image.owned_first = 0;
    }
    return progress == png::Progress::end;
}

oa_ref32 pngfile::pack_rgb565(ImageBuffers& buffers) {
    if (!image.owned_second && image.owned_first) {
        image.owned_second =
            buffers.allocate(static_cast<std::size_t>(width) * height * cached_pixel_bytes);
        const auto* indices = buffers.bytes(image.owned_first).data();
        auto* out = reinterpret_cast<uint16_t*>(buffers.bytes(image.owned_second).data());
        for (uint32_t y = 0; y < height; ++y) {
            for (uint32_t x = 0; x < width; ++x) {
                const auto& colour = palette[*indices++];
                *out++ = picture_sample(colour.red, colour.green, colour.blue, false);
            }
        }
    }
    return image.owned_second;
}

int32_t render_jpeg_open_file(
    const char* path,
    std::span<const uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    int32_t quality,
    std::span<const uint8_t> palette
) {
    std::vector<uint8_t> expanded;
    const std::unique_ptr<std::FILE, int (*)(std::FILE*)> file(
        oa::platform::open_file(path, "wb"), &std::fclose
    );
    if (!file) {
        oa::platform::log_message("can't open %s\n", path);
        return 0;
    }
    if (!palette.empty()) {
        constexpr std::size_t channels = 3;
        if (palette.size() != 256 * channels ||
            static_cast<uint64_t>(width) * height != pixels.size() ||
            pixels.size() > expanded.max_size() / channels)
            return 0;
        expanded.resize(pixels.size() * channels);
        auto out = expanded.begin();
        for (const uint8_t index : pixels)
            out = std::copy_n(palette.data() + index * channels, channels, out);
        pixels = expanded;
    }
    return oa::formats::jpeg::encode(file.get(), pixels, width, height, quality) ? 1 : 0;
}

namespace {

/// Requires an operation only on paths that use it.
template <class Operation>
Operation image_operation(Operation operation, const char* name) {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

/// Marks a surface already held by the interface when it joins the image cache.
int32_t claim_surface_slot(
    const KingdomsUi& ui, int32_t surface, uint32_t flags, const ImageSlotHooks& hooks
) {
    constexpr uint32_t surface_flag = 0x800;
    if (surface == -1) {
        return -1;
    }
    return image_operation(hooks.claim, "text_claim_image_slot")(
        hooks.context, ui.image_handler, surface, flags | surface_flag
    );
}

} // namespace

int32_t render_claim_image_slot(
    const KingdomsUi& ui,
    oa_ref32 frame,
    uint32_t flags,
    oa_ref32 palette,
    const ImageSlotHooks& hooks
) {
    if (!frame) {
        return -1;
    }
    const int32_t surface = image_operation(hooks.store_frame, "SurfaceHandler::store_frame")(
        hooks.context, ui.firesurf, frame, palette
    );
    return claim_surface_slot(ui, surface, flags, hooks);
}

int32_t render_claim_image_slot_from_lookup(
    const KingdomsUi& ui,
    uint32_t width,
    uint32_t height,
    oa_ref32 pixels,
    uint32_t flags,
    const ImageSlotHooks& hooks
) {
    const int32_t surface = image_operation(hooks.store_pixels, "SurfaceHandler::store_pixels")(
        hooks.context, ui.firesurf, width, height, pixels
    );
    return claim_surface_slot(ui, surface, flags, hooks);
}

uint32_t
render_read_image_slot_field(const KingdomsUi& ui, int32_t index, const ImageSlotHooks& hooks) {
    return image_operation(hooks.read, "render_image_slot_dword")(
        hooks.context, ui.image_handler, index
    );
}
} // namespace oa::kingdoms::present::core
