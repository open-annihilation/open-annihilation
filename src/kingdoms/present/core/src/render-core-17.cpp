// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clipped 16-bit frame draws and software texture lifetime.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/present/palette.hpp"

#include <algorithm>
#include <cstring>
#include <new>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_17() noexcept {
    return {};
}

namespace {

using oa::base::game_math::truncate_low32;
using Vertices = std::span<const HandlerVertex>;
using Indices = std::span<const uint16_t>;

constexpr uint32_t left_side = 1, right_side = 2, top_side = 4, bottom_side = 8;
constexpr int32_t points = 1, pairs = 2, strip = 3;
constexpr uint16_t opaque = 0x8000;
constexpr int32_t sample_step = 1 << 16;
constexpr int32_t packed_rows = 8, index_runs = 7;

/// Requires a binding for every operation reached by a draw.
template <class F>
F require(F fn, std::string_view name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

/// Subtracts screen coordinates with 32-bit wrap before conversion to double.
int32_t difference(int32_t a, int32_t b) {
    return int32_t(uint32_t(a) - uint32_t(b));
}

/// Rounds the ratio, product and sum separately to double, then truncates towards zero.
int32_t intersection(int32_t edge, int32_t x, int32_t u, int32_t y, int32_t v) {
    const double ratio = double(difference(edge, x)) / difference(u, x);
    const volatile double offset = ratio * difference(v, y);
    return truncate_low32(offset + y);
}

/// Packs diffuse colour with bit 31 becoming the interface mark.
uint16_t sample(uint32_t colour) {
    return uint16_t(
        palette::pack_sample(uint8_t(colour >> 16), uint8_t(colour >> 8), uint8_t(colour)) |
        ((colour >> 16) & opaque)
    );
}

/// Compares fractional coordinates with integer boundaries before truncating either coordinate.
void plot(surface::Frame& frame, const HandlerVertex& vertex) {
    const double y = vertex.y, x = vertex.x;
    if (y < frame.clip_bottom() && y >= frame.clip_top() && x < frame.clip_right() &&
        x >= frame.clip_left()) {
        const auto colour = sample(vertex.colour);
        if (colour & opaque)
            frame.pixels()[truncate_low32(y) * frame.stride() + truncate_low32(x)] = colour;
    }
}

/// Walks independent vertex pairs, consuming the partner even for an odd count.
template <class At>
void draw_pairs(SoftwareBackend& backend, int32_t count, At at) {
    if (count <= 0)
        return;
    const uint32_t pair_count = (uint32_t(count) + 1) >> 1;
    for (uint32_t i = 0; i < pair_count; ++i) {
        const auto& first = at(2 * i);
        const auto& last = at(2 * i + 1);
        backend.draw_line(
            truncate_low32(first.x),
            truncate_low32(first.y),
            truncate_low32(last.x),
            truncate_low32(last.y),
            sample(last.colour)
        );
    }
}

/// Keeps the truncated end of each segment for the next segment.
template <class At>
void draw_strip(SoftwareBackend& backend, int32_t count, At at) {
    const auto& first = at(0);
    int32_t x = truncate_low32(first.x), y = truncate_low32(first.y);
    for (int32_t i = 1; i < count; ++i) {
        const auto& last = at(uint32_t(i));
        const int32_t u = truncate_low32(last.x), v = truncate_low32(last.y);
        backend.draw_line(x, y, u, v, sample(last.colour));
        x = u;
        y = v;
    }
}

} // namespace

uint32_t render_clip_outcode(const surface::Frame& frame, int32_t x, int32_t y) {
    uint32_t code = 0;
    if (x < frame.clip_left())
        code = left_side;
    else if (x >= frame.clip_right())
        code = right_side;
    if (y < frame.clip_top())
        code |= top_side;
    else if (y >= frame.clip_bottom())
        code |= bottom_side;
    return code;
}

bool render_clip_segment(
    const surface::Frame& frame, int32_t& x, int32_t& y, int32_t& u, int32_t& v
) {
    auto first = render_clip_outcode(frame, x, y);
    auto last = render_clip_outcode(frame, u, v);
    while (first || last) {
        if (first & last)
            return true;
        const auto side = first ? first : last;
        int32_t column, row;
        if (side & (left_side | right_side)) {
            column = (side & left_side) ? frame.clip_left() : difference(frame.clip_right(), 1);
            row = intersection(column, x, u, y, v);
        } else {
            row = (side & top_side) ? frame.clip_top() : difference(frame.clip_bottom(), 1);
            column = intersection(row, y, v, x, u);
        }
        if (first) {
            x = column;
            y = row;
            first = render_clip_outcode(frame, x, y);
        } else {
            u = column;
            v = row;
            last = render_clip_outcode(frame, u, v);
        }
    }
    return false;
}

void SoftwareBackend::draw_line(int32_t x, int32_t y, int32_t u, int32_t v, uint16_t colour) {
    if (render_clip_segment(frame, x, y, u, v))
        return;
    const int32_t pitch = frame.stride();
    int32_t position = y * pitch + x;
    const int32_t end = v * pitch + u;
    int32_t major_step = u > x ? 1 : -1;
    int32_t minor_step = v > y ? pitch : -pitch;
    int32_t major = int32_t(2u * uint32_t(std::abs(u - x)));
    int32_t minor = int32_t(2u * uint32_t(std::abs(v - y)));
    if (major <= minor) {
        std::swap(major, minor);
        std::swap(major_step, minor_step);
    }
    int32_t error = -(major >> 1);
    frame.pixels()[position] = colour;
    while (position != end) {
        error = int32_t(uint32_t(error) + uint32_t(minor));
        if (error >= 0) {
            error = difference(error, major);
            position += minor_step;
        }
        position += major_step;
        frame.pixels()[position] = colour;
    }
}

void SoftwareBackend::plot_points(Vertices vertices, int32_t count) {
    for (int32_t i = 0; i < count; ++i)
        plot(frame, vertices[size_t(i)]);
}

void SoftwareBackend::plot_indexed_points(
    Vertices vertices, int32_t, Indices indices, int32_t count
) {
    for (int32_t i = 0; i < count; ++i)
        plot(frame, vertices[indices[size_t(i)]]);
}

void SoftwareBackend::draw_lines(Vertices vertices, int32_t count) {
    draw_pairs(*this, count, [&](uint32_t i) -> const HandlerVertex& { return vertices[i]; });
}

void SoftwareBackend::draw_indexed_lines(
    Vertices vertices, int32_t, Indices indices, int32_t count
) {
    draw_pairs(*this, count, [&](uint32_t i) -> const HandlerVertex& {
        return vertices[indices[i]];
    });
}

void SoftwareBackend::draw_line_strip(Vertices vertices, int32_t count) {
    draw_strip(*this, count, [&](uint32_t i) -> const HandlerVertex& { return vertices[i]; });
}

void SoftwareBackend::draw_indexed_strip(
    Vertices vertices, int32_t, Indices indices, int32_t count
) {
    draw_strip(*this, count, [&](uint32_t i) -> const HandlerVertex& {
        return vertices[indices[i]];
    });
}

void SoftwareBackend::draw_batch(int32_t mode, Vertices vertices, int32_t count) {
    switch (mode) {
    case points:
        plot_points(vertices, count);
        break;
    case pairs:
        draw_lines(vertices, count);
        break;
    case strip:
        draw_line_strip(vertices, count);
        break;
    }
}

void SoftwareBackend::draw_indexed_batch(
    int32_t mode, Vertices vertices, int32_t vertex_count, Indices indices, int32_t count
) {
    switch (mode) {
    case points:
        plot_indexed_points(vertices, vertex_count, indices, count);
        break;
    case pairs:
        draw_indexed_lines(vertices, vertex_count, indices, count);
        break;
    case strip:
        draw_indexed_strip(vertices, vertex_count, indices, count);
        break;
    }
}

namespace {

/// Counts samples at one byte for indexed storage and two otherwise.
uint32_t storage_bytes(const SoftwareTexture& texture) {
    const uint32_t bytes_per_pixel = texture.indices ? 1u : 2u;
    return bytes_per_pixel * texture.height * texture.width;
}

/// Counts the finished texture, comparing the wrapped totals as signed values.
oa_ref32 register_texture(
    SoftwareBackend& backend,
    int32_t format,
    int32_t width,
    int32_t height,
    oa_ref32 pixels,
    oa_ref32 palette,
    bool copy
) {
    const auto handle = backend.buffers.allocate(sizeof(SoftwareTexture));
    auto* record = new (backend.buffers.bytes(handle).data()) SoftwareTexture{};
    const auto& texture = require(backend.hooks.build, "render_build_texture")(
        *record,
        backend.hooks.pixels,
        pixels,
        uint32_t(format),
        uint32_t(width),
        uint32_t(height),
        palette,
        uint8_t(copy)
    );
    auto& counts = backend.counts;
    counts.textures = int32_t(uint32_t(counts.textures) + 1);
    if (counts.textures > counts.most_textures)
        counts.most_textures = counts.textures;
    counts.bytes = int32_t(uint32_t(counts.bytes) + storage_bytes(texture));
    if (counts.bytes > counts.most_bytes)
        counts.most_bytes = counts.bytes;
    return handle;
}

} // namespace

oa_ref32 SoftwareBackend::track_create(
    int32_t format, int32_t width, int32_t height, oa_ref32 pixels, int32_t, oa_ref32 palette
) {
    return register_texture(*this, format, width, height, pixels, palette, true);
}

oa_ref32 SoftwareBackend::bind_surface(
    int32_t format, int32_t width, int32_t height, oa_ref32 pixels, oa_ref32 palette
) {
    return register_texture(*this, format, width, height, pixels, palette, false);
}

void SoftwareBackend::track_bytes(const SoftwareTexture& texture) {
    counts.changed = int32_t(uint32_t(counts.changed) + 1);
    counts.changed_bytes = int32_t(uint32_t(counts.changed_bytes) + storage_bytes(texture));
}

void SoftwareBackend::set_surface_palette(SoftwareTexture& texture, oa_ref32 palette) {
    render_set_texture_palette(texture, palette);
}

void SoftwareBackend::release_surface(oa_ref32& handle) {
    if (!handle)
        return;
    auto& texture = *reinterpret_cast<SoftwareTexture*>(buffers.bytes(handle).data());
    counts.textures = difference(counts.textures, 1);
    counts.bytes = int32_t(uint32_t(counts.bytes) - storage_bytes(texture));
    require(hooks.release_pixels, "render_release_flagged_pair")(texture, hooks.pixels);
    buffers.release(handle);
    handle = 0;
}

oa_ref32 SoftwareBackend::pack_palette(std::span<const ImageColour, 256> entries) {
    palette::Ramp ramp;
    oa_ref32 handle;
    try {
        handle = buffers.allocate(sizeof(ramp.samples));
    } catch (const std::bad_alloc&) {
        return 0;
    }
    palette::pack_ramp(
        {reinterpret_cast<const uint8_t*>(entries.data()), entries.size_bytes()}, ramp
    );
    std::memcpy(buffers.bytes(handle).data(), ramp.samples.data(), sizeof(ramp.samples));
    return handle;
}

void SoftwareBackend::free_block(oa_ref32& handle) {
    buffers.release(handle);
    handle = 0;
}

uint32_t SoftwareBackend::setup_frame(
    oa_ref32 device,
    oa_ref32 window,
    int32_t,
    int32_t width,
    int32_t height,
    int32_t depth,
    int32_t flags,
    int32_t fullscreen
) {
    require(hooks.configure, "configure draw prefix")(
        hooks.context, record.draw, device, window, width, height, depth, flags, fullscreen, true
    );
    return require(hooks.open_frame, "open software frame")(hooks.context, record);
}

namespace {

/// Resolves the frame owner's sample blocks just for the duration of a draw.
template <auto draw>
void write_span(void*, const PictureAccess& access, const SoftwareSpan& span) {
    const auto resolve = require(access.resolve, "resolve_texture_pixels");
    const auto& texture = span.texture;
    blit::Picture picture{};
    picture.width = int32_t(texture.width);
    picture.height = int32_t(texture.height);
    if (texture.indices) {
        picture.indices = resolve(access.context, texture.indices);
        picture.packed = picture.indices;
    }
    if (texture.samples)
        picture.colours =
            reinterpret_cast<const uint16_t*>(resolve(access.context, texture.samples));
    if (texture.palette)
        picture.ramp = reinterpret_cast<const uint16_t*>(resolve(access.context, texture.palette));
    draw(span.frame, picture, span.draw);
}

/// Selects corner weights ahead of half blending when both are set.
blit::Blend blend_mode(const SoftwareBackend& backend) {
    if (backend.record.weighted_blend)
        return blit::Blend::weighted;
    return backend.record.blend_enabled ? blit::Blend::average : blit::Blend::copy;
}

/// Reads the clockwise corner weights.
blit::Shade weights(const HandlerQuad& quad) {
    constexpr int alpha_shift = 24;
    return {
        uint8_t(quad[0].colour >> alpha_shift),
        uint8_t(quad[1].colour >> alpha_shift),
        uint8_t(quad[2].colour >> alpha_shift),
        uint8_t(quad[3].colour >> alpha_shift)
    };
}

/// Truncates opposite corners before testing the rectangle.
blit::Draw rectangle(const HandlerQuad& quad) {
    blit::Draw draw{};
    draw.dest_y = truncate_low32(quad[0].y);
    draw.dest_bottom = truncate_low32(quad[2].y);
    draw.dest_x = truncate_low32(quad[0].x);
    draw.dest_right = truncate_low32(quad[2].x);
    return draw;
}

/// Adjusts the far edge using the span remaining after clipping the near edge.
/// Each ratio, product and sum rounds to double before the next step.
void trim_axis(
    int32_t& start, int32_t& end, int32_t low, int32_t high, double& first, double& last
) {
    if (start < low) {
        const double fraction = double(difference(low, start)) / difference(end, start);
        const volatile double delta = (last - first) * fraction;
        first += delta;
        start = low;
    }
    if (end > high) {
        const double fraction = double(difference(end, high)) / difference(end, start);
        const volatile double delta = (last - first) * fraction;
        last -= delta;
        end = high;
    }
}

/// Rounds a normalised texture coordinate to the nearest sample by adding half then truncating.
int32_t coordinate(int32_t extent, double position) {
    constexpr double half_sample = 0.5;
    const volatile double product = extent * position;
    return truncate_low32(product + half_sample);
}

/// Forms a wrapped 16.16 numerator before signed division.
int32_t step(int32_t end, int32_t start, int32_t length) {
    return int32_t(uint32_t(difference(end, start)) * sample_step) / length;
}

} // namespace

SoftwareSpanHooks software_span_writers() {
    SoftwareSpanHooks spans{};
    constexpr SoftwareSpanHooks::Writer group[] = {
        write_span<blit::copy_picture>,
        write_span<blit::scale_picture>,
        write_span<blit::copy_picture>,
        write_span<blit::scale_picture>,
        write_span<blit::copy_packed_rows>,
        write_span<blit::scale_packed_rows>,
        write_span<blit::copy_index_runs>,
        write_span<blit::scale_packed_rows>
    };
    for (size_t i = 0; i < spans.writers.size(); i += std::size(group))
        std::copy_n(group, std::size(group), spans.writers.data() + i);
    return spans;
}

void SoftwareBackend::blit_sprite(const SoftwareTexture& texture, const HandlerQuad& quad) {
    SoftwareSpan span{frame, texture, rectangle(quad)};
    auto& d = span.draw;
    if (d.dest_y >= frame.clip_bottom() || d.dest_bottom <= frame.clip_top() ||
        d.dest_x >= frame.clip_right() || d.dest_right <= frame.clip_left() ||
        d.dest_y >= d.dest_bottom || d.dest_x >= d.dest_right)
        return;
    double top = quad[0].v, bottom = quad[2].v, left = quad[0].u, right = quad[2].u;
    trim_axis(d.dest_y, d.dest_bottom, frame.clip_top(), frame.clip_bottom(), top, bottom);
    trim_axis(d.dest_x, d.dest_right, frame.clip_left(), frame.clip_right(), left, right);
    const auto rows = int32_t(texture.height);
    const auto columns = int32_t(texture.width);
    d.source_y = coordinate(rows, top);
    d.source_bottom = coordinate(rows, bottom);
    d.source_x = coordinate(columns, left);
    d.source_right = coordinate(columns, right);
    if (d.source_y == rows)
        d.source_y = difference(d.source_y, 1);
    if (d.source_x == columns)
        d.source_x = difference(d.source_x, 1);
    const auto width = d.dest_right - d.dest_x;
    d.x_step = step(d.source_right, d.source_x, width);
    d.y_step = step(d.source_bottom, d.source_y, d.dest_bottom - d.dest_y);
    const bool scaled = d.x_step != sample_step || d.y_step != sample_step;
    span.paired = (d.dest_x & 1) == 0 && (width & 1) == 0;
    if (span.paired && !scaled && !texture.palette)
        span.paired = (d.source_x & 1) == 0;
    d.blend = blend_mode(*this);
    d.keyed = record.key_enabled != 0;

    enum Kind : size_t { indexed, direct, packed, runs, kind_count };

    const auto kind = texture.format == packed_rows  ? packed
                      : texture.format == index_runs ? runs
                      : texture.samples              ? direct
                                                     : indexed;
    constexpr size_t key_settings = 2, scale_settings = 2;
    const size_t slot =
        ((size_t(d.blend) * key_settings + d.keyed) * kind_count + kind) * scale_settings + scaled;
    ++draws[slot];
    if (d.keyed)
        d.key = texture.indices ? record.index_key : record.sample_key;
    if (record.weighted_blend)
        d.shade = weights(quad);
    require(spans.writers[slot], "software span")(spans.context, hooks.pixels, span);
}

namespace {

constexpr uint32_t red_blue = 0x7c1f, green = 0x03e0;
constexpr int channel_bits = 5;
constexpr uint32_t full_weight = 1u << channel_bits;
constexpr int weight_shift = 19; // 16 fractional bits and three low coverage bits

/// Combines adjacent samples in screen order without assuming word alignment.
uint32_t pair_bits(const uint16_t* pixels) {
    return pixels[0] | (uint32_t(pixels[1]) << 16);
}

/// Writes two samples from low to high.
void put_pair(uint16_t* pixels, uint32_t pair) {
    pixels[0] = uint16_t(pair);
    pixels[1] = uint16_t(pair >> 16);
}

/// Halves whole groups of four in pairs on the fast path. The low blue bit of
/// the second sample becomes the interface mark of the first.
void halve_row(uint16_t* row, int32_t width, bool fast) {
    constexpr uint32_t half_mask = 0x3def, pair_mask = 0x7bdf7bdf;
    constexpr int32_t group = 4;
    const int32_t paired = fast ? width - width % group : 0;
    for (int32_t i = paired; i < width; ++i)
        row[i] = uint16_t((row[i] >> 1) & half_mask);
    for (int32_t i = 0; i < paired; i += 2)
        put_pair(row + i, (pair_bits(row + i) & pair_mask) >> 1);
}

/// Interpolates an inverted corner weight at a row of the clipped rectangle.
int32_t edge_weight(uint8_t first, uint8_t last, int32_t row, int32_t height) {
    constexpr uint32_t maximum = 255;
    return int32_t((maximum - first) * uint32_t(height - row) + (maximum - last) * uint32_t(row)) /
           height;
}

/// Shades a row with five-bit weights. Fast pairs lose the low red bit of the first sample.
void shade_row(uint16_t* row, int32_t width, int32_t left, int32_t right, bool fast) {
    const uint32_t increment = uint32_t(step(right, left, width));
    uint32_t weight = uint32_t(left) * sample_step;
    if (fast && (width & 1) == 0) {
        constexpr uint32_t high = (red_blue << 16) | green, low = (green << 16) | red_blue;
        for (int32_t i = 0; i < width; i += 2) {
            const uint32_t factor = weight >> weight_shift;
            const uint32_t pair = pair_bits(row + i);
            const auto first = (((pair & high) >> channel_bits) * factor) & high;
            const auto second = (((pair & low) * factor) & high) >> channel_bits;
            put_pair(row + i, first | second);
            weight += 2 * increment;
        }
    } else {
        for (int32_t i = 0; i < width; ++i) {
            const uint32_t k = weight >> weight_shift;
            const uint32_t factor = fast ? k : full_weight - k;
            const uint32_t pixel = row[i];
            row[i] = uint16_t(
                ((((pixel & red_blue) * factor) >> channel_bits) & red_blue) |
                ((((pixel & green) * factor) >> channel_bits) & green)
            );
            weight += increment;
        }
    }
}

} // namespace

void SoftwareBackend::fill_span(const HandlerQuad& quad) {
    const auto d = rectangle(quad);
    const auto top = std::max(d.dest_y, frame.clip_top());
    const auto bottom = std::min(d.dest_bottom, frame.clip_bottom());
    const auto left = std::max(d.dest_x, frame.clip_left());
    const auto right = std::min(d.dest_right, frame.clip_right());
    if (top >= bottom || left >= right)
        return;
    const auto mode = blend_mode(*this);
    const auto corners = record.weighted_blend ? weights(quad) : blit::Shade{};
    const int32_t width = right - left, height = bottom - top;
    for (int32_t y = top; y < bottom; ++y) {
        auto* row = frame.pixels() + y * frame.stride() + left;
        switch (mode) {
        case blit::Blend::copy:
            std::fill_n(row, width, opaque);
            break;
        case blit::Blend::average:
            halve_row(row, width, fast_fill);
            break;
        case blit::Blend::weighted:
            shade_row(
                row,
                width,
                edge_weight(corners.top_left, corners.bottom_left, y - top, height),
                edge_weight(corners.top_right, corners.bottom_right, y - top, height),
                fast_fill
            );
            break;
        }
    }
}

} // namespace oa::kingdoms::present::core
