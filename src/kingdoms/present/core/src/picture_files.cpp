// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture files and the interface's image cache.
#include "oa/kingdoms/present/core.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <new>

namespace oa::kingdoms::present::core {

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

/// Marks a surface already held by the interface when it joins the image cache.
int32_t claim_surface_slot(
    const KingdomsUi& ui, int32_t surface, uint32_t flags, const ImageSlotHooks& hooks
) {
    constexpr uint32_t surface_flag = 0x800;
    if (surface == -1) {
        return -1;
    }
    return require_hook(hooks.claim, "text_claim_image_slot", not_implemented)(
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
    const int32_t surface =
        require_hook(hooks.store_frame, "SurfaceHandler::store_frame", not_implemented)(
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
    const int32_t surface =
        require_hook(hooks.store_pixels, "SurfaceHandler::store_pixels", not_implemented)(
            hooks.context, ui.firesurf, width, height, pixels
        );
    return claim_surface_slot(ui, surface, flags, hooks);
}

uint32_t
render_read_image_slot_field(const KingdomsUi& ui, int32_t index, const ImageSlotHooks& hooks) {
    return require_hook(hooks.read, "render_image_slot_dword", not_implemented)(
        hooks.context, ui.image_handler, index
    );
}
} // namespace oa::kingdoms::present::core
