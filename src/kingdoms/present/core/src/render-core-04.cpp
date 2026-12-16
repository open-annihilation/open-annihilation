// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reading saved pictures, packing model pieces and updating display colours.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/present/drawing/display.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_04() noexcept {
    static constexpr std::string_view pending[]{"render_closest_palette_index"};
    return pending;
}

namespace {

/// Connects the display's active slot to the shared draw-target operations.
struct TargetAccess : PictureAccess {
    using Display = CursorDisplay;

    /// Returns the active selection flag.
    static int32_t use_active_surface(const Display& display) noexcept {
        return display.use_active;
    }

    /// Stores the active selection flag.
    static void set_use_active_surface(Display& display, int32_t value) noexcept {
        display.use_active = value;
    }

    /// An idle display need not have a live reference in the active slot.
    const PictureSurface* active_surface(const Display& display) const noexcept {
        if (!display.use_active)
            return nullptr;
        if (!resolve)
            not_implemented("active surface address");
        return reinterpret_cast<const PictureSurface*>(resolve(context, display.active));
    }

    /// Stores the selected surface's reference.
    void set_active_surface(Display& display, PictureSurface* surface) const noexcept {
        if (!refer)
            not_implemented("active surface reference");
        display.active = refer(context, surface);
    }

    /// An idle lock leaves its output untouched.
    static const PictureSurface* idle_surface(const Display&) noexcept { return nullptr; }
};

/// Subtracts a signed hotspot coordinate with 32-bit wrap.
int32_t from_origin(int32_t position, int16_t origin) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(position) - static_cast<uint32_t>(origin));
}

} // namespace

int32_t lock_display_surface(
    const PictureAccess& access, const CursorDisplay& display, PictureSurface& out
) noexcept {
    return oa::present::drawing::lock_display_surface(TargetAccess{access}, display, out);
}

int32_t unlock_display_surface() noexcept {
    return oa::present::drawing::unlock_display_surface();
}

int32_t render_fill_surface(
    const PictureAccess& access, PictureSurface& surface, uint32_t colour
) noexcept {
    return oa::present::drawing::clear_surface(access, surface, static_cast<uint8_t>(colour));
}

void render_mark_surface_slot(
    const PictureAccess& access, CursorDisplay& display, PictureSurface& surface
) noexcept {
    oa::present::drawing::set_active_surface(TargetAccess{access}, display, &surface);
}

void render_blit_origin_shifted_rect(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y
) noexcept {
    render_copy_rect_clipped(
        access, dst, src, from_origin(x, src.origin_x), from_origin(y, src.origin_y)
    );
}

void render_shift_by_origin(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y,
    uint8_t key
) noexcept {
    render_copy_rect_keyed(
        access, dst, src, from_origin(x, src.origin_x), from_origin(y, src.origin_y), key
    );
}

void copy_rect_keyed(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& position,
    uint8_t key
) noexcept {
    gui_blit_color_keyed_rect(access, dst, src, area, position, key);
}

void copy_tile(
    const PictureAccess& access, PictureSurface& dst, int32_t x, int32_t y, const uint8_t* pixels
) noexcept {
    render_copy_tile_block(access, dst, x, y, pixels);
}

uint32_t SavedPictureDimensions::allocation_size() const noexcept {
    const uint32_t columns = oa::base::bytes::load_le32(width);
    const uint32_t rows = oa::base::bytes::load_le32(height);
    const uint64_t total = sizeof(PictureSurface) + static_cast<uint64_t>(columns) * rows;
    if (total > oa::data::save_bank::bank_image_byte_limit)
        return 0;
    return static_cast<uint32_t>(total);
}

oa_ref32 render_log_loaded_surface(
    oa::data::save_bank::Bank& bank, ImageBuffers& images, const PictureAccess& access
) {
    using namespace oa::data::save_bank;

    SavedPictureDimensions dimensions{};
    bank_blob_seek(&bank, 0);
    if (bank_blob_read(&bank, &dimensions, sizeof dimensions) < sizeof dimensions)
        return 0;

    const uint32_t width = oa::base::bytes::load_le32(dimensions.width);
    const uint32_t height = oa::base::bytes::load_le32(dimensions.height);
    const auto size = dimensions.allocation_size();
    if (!size)
        return 0;
    if (!access.refer)
        not_implemented("picture pixel reference");
    const auto block = images.allocate(size);
    const auto bytes = images.bytes(block);
    auto* rows = bytes.data() + sizeof(PictureSurface);
    PictureSurface surface{};
    const auto pitch = static_cast<int32_t>(width);
    access.describe(surface, pitch, static_cast<int32_t>(height), pitch, rows, 0, 0);
    // Even a zero-area picture keeps the inclusive edges of both dimensions.
    set_surface_clip(
        surface, 0, 0, static_cast<int32_t>(width - 1u), static_cast<int32_t>(height - 1u), access
    );
    std::memcpy(bytes.data(), &surface, sizeof surface);
    for (int32_t row = 0; row < surface.height; ++row) {
        auto* target = rows + static_cast<size_t>(row) * width;
        if (static_cast<int32_t>(bank_blob_read(&bank, target, width)) < pitch) {
            images.release(block);
            return 0;
        }
    }
    return block;
}

namespace {

constexpr uint32_t alignment_mask = sizeof(uint32_t) - 1;
constexpr int32_t minimum_face_vertices = 3;

/// Resolves a live model reference.
const uint8_t* resolve(const PictureAccess& access, oa_ref32 ref) {
    if (!access.resolve)
        not_implemented("model reference");
    return access.resolve(access.context, ref);
}

/// Reads a packed record without assuming alignment.
template <typename Record>
Record read_record(const uint8_t* bytes) {
    Record result;
    std::memcpy(&result, bytes, sizeof result);
    return result;
}

/// A measuring pass advances the same cursor without a destination.
struct NodeWriter {
    const PictureAccess& access;
    std::span<uint8_t>* destination{};
    oa_ref32 next{};

    /// Reserves one block and leaves the alignment bytes untouched.
    oa_ref32 reserve(uint32_t bytes) {
        const auto start = next;
        next = (next + bytes + alignment_mask) & ~alignment_mask;
        if (destination) {
            const auto padded = next - start;
            if (padded > destination->size())
                throw std::length_error("packed model piece");
            *destination = destination->subspan(padded);
        }
        return start;
    }

    /// Keeps a destination reference even for an empty array.
    oa_ref32 array(oa_ref32 source, uint32_t bytes) {
        auto* target = destination ? destination->data() : nullptr;
        const auto start = reserve(bytes);
        if (target && bytes)
            std::memcpy(target, resolve(access, source), bytes);
        return start;
    }

    /// Includes the terminating byte of a present string.
    oa_ref32 text(oa_ref32 source) {
        if (!source)
            return 0;
        const auto* bytes = reinterpret_cast<const char*>(resolve(access, source));
        const auto size = static_cast<uint32_t>(std::strlen(bytes)) + 1u;
        auto* target = destination ? destination->data() : nullptr;
        const auto start = reserve(size);
        if (target)
            std::memcpy(target, bytes, size);
        return start;
    }

    /// Packs all face headers together, followed by each face's private arrays.
    oa_ref32 faces(const PackedNode& node) {
        auto* target = destination ? destination->data() : nullptr;
        const auto start =
            reserve(static_cast<uint32_t>(node.face_count) * uint32_t{sizeof(PackedFace)});
        if (node.face_count > 0) {
            const auto* source = resolve(access, node.faces);
            for (int32_t i = 0; i < node.face_count; ++i) {
                auto face = read_record<PackedFace>(source);
                if (face.corner_data)
                    face.corner_data =
                        array(face.corner_data, face.corners * uint32_t{sizeof(uint32_t)});
                face.indices = array(face.indices, face.corners * uint32_t{sizeof(uint16_t)});
                face.texture = text(face.texture);
                if (target) {
                    std::memcpy(target, &face, sizeof face);
                    target += sizeof face;
                }
                source += sizeof face;
            }
        }
        return start;
    }

    /// Places a piece header before its payload and its linked pieces.
    oa_ref32 piece(PackedNode node) {
        auto* target = destination ? destination->data() : nullptr;
        const auto start = reserve(sizeof node);
        node.name = text(node.name);
        node.secondary_name = text(node.secondary_name);
        node.vertices = array(
            node.vertices, static_cast<uint32_t>(node.vertex_count) * uint32_t{sizeof(ModelPoint)}
        );
        node.faces = faces(node);
        if (node.sibling)
            node.sibling = piece(read_record<PackedNode>(resolve(access, node.sibling)));
        if (node.child)
            node.child = piece(read_record<PackedNode>(resolve(access, node.child)));
        if (target)
            std::memcpy(target, &node, sizeof node);
        return start;
    }
};

/// Adds two 32-bit values with wrap before comparing the signed result.
int32_t wrapping_sum(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Shifts a point into the parent's coordinate space.
ModelPoint shifted(ModelPoint point, ModelPoint offset) {
    return {
        wrapping_sum(point.x, offset.x),
        wrapping_sum(point.y, offset.y),
        wrapping_sum(point.z, offset.z)
    };
}

constexpr uint32_t main_owner = 0x4d41494e;
constexpr float setting_step = 1.0f / 24.0f;
constexpr double minimum_scale = 0.5;
constexpr double maximum_channel = 255.0;

/// Takes the main lock unless this draw already owns it.
bool acquire(PaletteLock& lock) {
    const auto& hooks = lock.hooks;
    if (!hooks.exchange)
        not_implemented("display lock exchange");
    while (hooks.exchange(hooks.context, main_owner)) {
        if (lock.owner == main_owner)
            return false;
        if (!hooks.wait)
            not_implemented("display lock wait");
        hooks.wait(hooks.context);
    }
    lock.owner = main_owner;
    return true;
}

/// Scales a channel in double precision, clipping only at the upper end before truncation.
uint8_t scaled(uint8_t channel, float scale) {
    const double value = static_cast<double>(channel) * scale;
    return static_cast<uint8_t>(
        oa::base::game_math::truncate_to_int64(std::min(value, maximum_channel))
    );
}

} // namespace

oa_ref32 render_relocate_packed_node(
    std::span<uint8_t> destination,
    oa_ref32 base,
    const PackedNode& node,
    const PictureAccess& access
) {
    NodeWriter writer{access, &destination, base};
    writer.piece(node);
    return writer.next;
}

uint32_t render_packed_node_size(const PackedNode& node, const PictureAccess& access) {
    NodeWriter writer{access};
    writer.piece(node);
    return writer.next;
}

void render_node_bounds(
    const PackedNode& node,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
) {
    minimum = {};
    maximum = {};
    render_accumulate_bounds(node, {}, minimum, maximum, recurse, access);
}

void render_accumulate_bounds(
    const PackedNode& node,
    ModelPoint point,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
) {
    const auto origin = shifted(point, node.offset);
    if (node.vertex_count >= minimum_face_vertices) {
        const auto* vertex = resolve(access, node.vertices);
        for (int32_t i = 0; i < node.vertex_count; ++i) {
            const auto p = shifted(read_record<ModelPoint>(vertex), origin);
            maximum.x = std::max<int32_t>({maximum.x, p.x});
            minimum.x = std::min<int32_t>({minimum.x, p.x});
            maximum.y = std::max<int32_t>({maximum.y, p.y});
            minimum.y = std::min<int32_t>({minimum.y, p.y});
            maximum.z = std::max<int32_t>({maximum.z, p.z});
            minimum.z = std::min<int32_t>({minimum.z, p.z});
            vertex += sizeof(ModelPoint);
        }
    }
    if (recurse) {
        if (node.child)
            render_accumulate_bounds(
                read_record<PackedNode>(resolve(access, node.child)),
                origin,
                minimum,
                maximum,
                recurse,
                access
            );
        if (node.sibling)
            render_accumulate_bounds(
                read_record<PackedNode>(resolve(access, node.sibling)),
                point,
                minimum,
                maximum,
                recurse,
                access
            );
    }
}

PaletteUpdate::PaletteUpdate(
    PaletteDisplay& display,
    const ImageColour* source,
    int32_t first,
    int32_t count,
    PaletteLock& lock
)
    : lock_(lock), acquired_(acquire(lock)) {
    const float scale = display.scale;
    const auto end = wrapping_sum(first, count);
    if (first < end) {
        int32_t i = first;
        do {
            display.entries[i] = source[i - first];
            ++i;
        } while (i < end);

        // The scratch colours start at the absolute palette index, even for a partial run.
        i = first;
        do {
            const auto colour = source[i];
            scratch[i] = {
                scaled(colour.red, scale),
                scaled(colour.green, scale),
                scaled(colour.blue, scale),
                0
            };
            ++i;
        } while (i < end);
    }
}

PaletteUpdate::~PaletteUpdate() {
    if (acquired_) {
        lock_.owner = 0;
        lock_.hooks.exchange(lock_.hooks.context, 0);
        if (!lock_.hooks.signal)
            not_implemented("display lock signal");
        lock_.hooks.signal(lock_.hooks.context);
    }
}

int32_t render_copy_palette_run(
    PaletteDisplay& display,
    const ImageColour* source,
    int32_t first,
    int32_t count,
    PaletteLock& lock
) {
    const PaletteUpdate update(display, source, first, count, lock);
    return 1;
}

void render_scale_palette(PaletteDisplay& display, float setting, PaletteLock& lock) {
    const double step = static_cast<double>(setting) * setting_step;
    display.scale = static_cast<float>(step + minimum_scale);
    render_copy_palette_run(
        display, display.entries, 0, oa::formats::palette_sets::color_count, lock
    );
}

int32_t render_build_alpha_table(PaletteDisplay& display, ImageBuffers& images) {
    display.cursor.alpha = images.allocate(oa::formats::palette_sets::alpha_bytes);
    return 1;
}

} // namespace oa::kingdoms::present::core
