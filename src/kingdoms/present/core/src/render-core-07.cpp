// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Solid interface shapes and the lifetime of cursor animations and brush colours.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include <algorithm>
#include <cstring>
#include <istream>
#include <limits>
#include <optional>
#include <ostream>
#include <vector>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_07() noexcept {
    return {};
}

namespace {

constexpr int32_t no_slot = -1;
constexpr int32_t cursor_image_flags = 9;
constexpr int32_t cursor_version = 1;
constexpr int32_t byte_alpha_version = 2;
constexpr int32_t numeric_version = 3;
constexpr int32_t full_channel = 255;
constexpr int32_t name_bytes = 512;
constexpr int32_t texture_width = 9;
constexpr int32_t texture_height = 10;
constexpr int32_t direct_colour = 2;
constexpr int32_t copy_state = 4;
constexpr int32_t half_state = 5;
constexpr int32_t alpha_state = 6;
constexpr uint8_t half_opacity = 128;
constexpr uint16_t grey = 0xdddd;
constexpr uint32_t white = 0xffffffff;
constexpr uint32_t border = 2;

/// Reads the entire packed payload following a handler's call table.
template <class T, class H>
T payload(const H& record) {
    static_assert(sizeof(T) == sizeof(record.block_after_calls));
    T value{};
    std::memcpy(static_cast<void*>(&value), record.block_after_calls, sizeof value);
    return value;
}

/// Publishes the complete payload, including its carried bytes.
template <class H, class T>
void publish(H& record, const T& value) {
    static_assert(sizeof(T) == sizeof(record.block_after_calls));
    std::memcpy(record.block_after_calls, &value, sizeof value);
}

/// Counts whole entries in a live list.
template <class T>
uint32_t entries(HandlerArray list) {
    return list.begin ? (list.end - list.begin) / static_cast<uint32_t>(sizeof(T)) : 0;
}

/// Reads a packed entry by value, including colour entries at odd addresses.
template <class T>
T entry(const ImageBuffers& buffers, HandlerArray list, uint32_t index) {
    T value{};
    std::memcpy(
        static_cast<void*>(&value),
        buffers.bytes(list.begin).data() + index * sizeof(T),
        sizeof value
    );
    return value;
}

/// Writes one existing entry or the next entry in reserved space.
template <class T>
void store(ImageBuffers& buffers, HandlerArray list, uint32_t index, T value) {
    std::memcpy(buffers.bytes(list.begin).data() + index * sizeof(T), &value, sizeof value);
}

/// Doubles a full list. A byte distance between its endpoints must fit a signed word.
template <class T>
HandlerArray append(ImageBuffers& buffers, HandlerArray list, T value, const char* name) {
    constexpr uint32_t stride = sizeof(T);
    constexpr uint32_t max_entries = INT32_MAX / stride;
    const auto count = entries<T>(list);
    if (list.end == list.capacity) {
        if (count > max_entries / 2) {
            std::fprintf(stderr, "%s is full\n", name);
            std::abort();
        }
        const uint32_t bytes = (count ? count * 2 : 1) * stride;
        const auto block = buffers.allocate(bytes);
        if (count)
            std::memcpy(
                buffers.bytes(block).data(), buffers.bytes(list.begin).data(), count * stride
            );
        buffers.release(list.begin);
        list.begin = block;
        list.end = block + count * stride;
        list.capacity = block + bytes;
    }
    store(buffers, list, count, value);
    list.end += stride;
    return list;
}

/// Converts each completed signed pixel coordinate to single precision once.
HandlerQuad corners(
    uint32_t left, uint32_t top, uint32_t right, uint32_t bottom, uint32_t colour, float extent
) {
    const auto x0 = static_cast<float>(static_cast<int32_t>(left));
    const auto y0 = static_cast<float>(static_cast<int32_t>(top));
    const auto x1 = static_cast<float>(static_cast<int32_t>(right));
    const auto y1 = static_cast<float>(static_cast<int32_t>(bottom));
    return picture_quad(x0, y0, x1, y1, colour, extent, extent);
}

/// Both battle shapes select copy drawing before setting the flat drawing state.
void begin_shape(const HandlerDrawHooks& draw, oa_ref32 device) {
    constexpr int32_t flat = 7;
    const auto state = require_hook(draw.set_state, "set_state", not_implemented);
    state(draw.context, device, copy_state);
    state(draw.context, device, flat);
}

/// Keeps a solid texture alive through all the quads of one draw.
void paint(
    const HandlerDrawHooks& draw,
    uint16_t sample,
    std::optional<int32_t> state,
    std::span<const HandlerQuad> quads
) {
    auto* context = draw.context;
    const auto holder = require_hook(draw.holder, "draw holder", not_implemented);
    auto& current = holder(context);
    const auto device =
        require_hook(draw.acquire, "acquire renderer", not_implemented)(context, current);
    if (!state)
        begin_shape(draw, device);
    const auto query = require_hook(draw.query_value, "query_value", not_implemented);
    const int32_t width = query(context, device, texture_width);
    const int32_t height = query(context, device, texture_height);
    const int32_t area =
        static_cast<int32_t>(static_cast<uint32_t>(width) * static_cast<uint32_t>(height));
    {
        const std::vector<uint16_t> pixels(static_cast<uint32_t>(std::max(area, 0)), sample);
        auto handle = require_hook(draw.bind_surface, "bind_surface", not_implemented)(
            context, device, direct_colour, width, height, pixels, 0
        );
        const auto blend = require_hook(draw.set_state, "set_state", not_implemented);
        if (state)
            blend(context, device, *state);
        for (const auto& quad : quads)
            require_hook(draw.blit_sprite, "blit_sprite", not_implemented)(
                context, device, handle, quad
            );
        require_hook(draw.release_surface, "release_surface", not_implemented)(
            context, device, handle
        );
        if (state && *state != copy_state)
            blend(context, device, copy_state);
    }
    require_hook(draw.leave, "release renderer", not_implemented)(context, holder(context));
}

/// Returns a cursor's zero-terminated file or sequence name.
const char* name_text(const ImageBuffers& buffers, oa_ref32 ref) {
    return reinterpret_cast<const char*>(buffers.bytes(ref).data());
}

/// Creates an independently owned name, even for an empty slot.
oa_ref32 copy_name(ImageBuffers& buffers, const char* text) {
    const auto size = std::strlen(text) + 1;
    const auto ref = buffers.allocate(size);
    std::memcpy(buffers.bytes(ref).data(), text, size);
    return ref;
}

/// Folds the Latin capitals of an animation name.
char folded(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}

/// Compares cursor names without changing the spelling saved for a slot.
bool same_name(const char* a, const char* b) {
    while (folded(*a) == folded(*b)) {
        if (!*a)
            return true;
        ++a;
        ++b;
    }
    return false;
}

/// Tests whether an index selects live cursor art.
bool live(const CursorData& data, int32_t index) {
    return index >= 0 && index < cursor_slots && data.slots[index].references != 0;
}

/// Releases images in display order. An image operation can change the binding.
void drop_frames(CursorHandler& handler, CursorData& data, int32_t index) {
    if (data.images) {
        publish(handler.record, data);
        for (uint32_t i = 0; i < entries<int32_t>(data.slots[index].frames); ++i) {
            const auto id = entry<int32_t>(handler.buffers, data.slots[index].frames, i);
            require_hook(handler.images.release, "ImageHandler::release", not_implemented)(
                handler.images.context, data.images, id
            );
            data = payload<CursorData>(handler.record);
        }
    }
    data.slots[index].frames.end = data.slots[index].frames.begin;
}

/// Reads one counted name, reserving the final byte for its terminator.
bool read_name(std::istream& input, char (&text)[name_bytes]) {
    int32_t length{};
    if (!(input >> length) || length < 0 || length >= name_bytes) {
        input.setstate(std::ios::failbit);
        return false;
    }
    input.ignore(INT32_MAX, ' ');
    if (!input.read(text, length))
        return false;
    text[length] = '\0';
    return true;
}

/// Returns transparent black for a missing or free brush slot.
BrushColor color_at(const BrushHandler& brush, int32_t index) {
    const auto list = payload<HandlerArray>(brush.record);
    if (static_cast<uint32_t>(index) < entries<BrushColor>(list)) {
        const auto color = entry<BrushColor>(brush.buffers, list, static_cast<uint32_t>(index));
        if (!color.available)
            return color;
    }
    return {0, 0, 0, 0, 1};
}

} // namespace

/// Orders textured corners clockwise from the upper left.
HandlerQuad
picture_quad(float left, float top, float right, float bottom, uint32_t colour, float u, float v) {
    return {
        {{left, top, 0, 1, colour, 0, 0, 0},
         {right, top, 0, 1, colour, 0, u, 0},
         {right, bottom, 0, 1, colour, 0, u, v},
         {left, bottom, 0, 1, colour, 0, 0, v}}
    };
}

void submit_picture_quad(
    const HandlerDrawHooks& draw,
    oa_ref32 backend,
    oa_ref32 handle,
    const HandlerQuad& vertices,
    bool filter
) {
    constexpr int32_t linear = 2;
    constexpr int32_t nearest = 1;
    if (filter)
        require_hook(draw.set_state, "set_state", not_implemented)(draw.context, backend, linear);
    require_hook(draw.blit_sprite, "blit_sprite", not_implemented)(
        draw.context, backend, handle, vertices
    );
    if (filter)
        draw.set_state(draw.context, backend, nearest);
}

void render_picture_tiles(
    const HandlerDrawHooks& draw,
    oa_ref32 backend,
    const PictureTexture& texture,
    const PictureTiles& hooks,
    PicturePoint origin,
    int32_t width,
    int32_t height,
    uint32_t colour,
    const Picture* model,
    bool filter
) {
    const auto surface = texture.handle;
    const auto tw = texture.width;
    const auto th = texture.height;
    const auto picture = texture.source;
    if (tw <= 0 || th <= 0)
        not_implemented("picture tile dimensions");
    const uint32_t x = origin.x;
    const uint32_t y = origin.y;
    const int32_t columns = static_cast<int32_t>(uint32_t(tw) - 1 + width) / tw;
    const int32_t rows = static_cast<int32_t>(uint32_t(th) - 1 + height) / th;
    if (rows > 0 && columns > 0) {
        const auto source =
            model ? model->data
                  : require_hook(hooks.picture, "picture", not_implemented)(hooks.context, picture)
                        .pixels;
        const auto pixels =
            require_hook(hooks.pixels, "pixels", not_implemented)(hooks.context, source);
        if (uint64_t(width) * height > pixels.size() || uint64_t(tw) * th > hooks.tile.size())
            not_implemented("picture tile storage");
        for (int32_t row = 0; row < rows; ++row) {
            for (int32_t column = 0; column < columns; ++column) {
                const int32_t left = column * tw;
                const int32_t top = row * th;
                const int32_t w = std::min(width - left, tw);
                const int32_t h = std::min(height - top, th);
                for (int32_t line = 0; line < h; ++line) {
                    std::memcpy(
                        hooks.tile.data() + std::size_t(line) * tw,
                        pixels.data() + std::size_t(top + line) * width + left,
                        w
                    );
                }
                require_hook(hooks.refresh, "refresh", not_implemented)(
                    hooks.context, backend, surface
                );
                const float x0 = static_cast<float>(static_cast<int32_t>(x + left));
                const int32_t y0 = static_cast<int32_t>(y + top);
                // Models round both origins before adding the tile extent.
                // The radar and scene nodes keep the row in extended precision.
                const auto vertices = picture_quad(
                    x0,
                    static_cast<float>(y0),
                    x0 + static_cast<float>(w),
                    model ? static_cast<float>(y0) + static_cast<float>(h)
                          : static_cast<float>(double(y0) + h),
                    colour,
                    static_cast<float>(double(w) / tw),
                    static_cast<float>(double(h) / th)
                );
                submit_picture_quad(draw, backend, surface, vertices, filter);
            }
        }
    }
}

namespace {
/// A leaf has one binding, even when its pixels are uploaded in several parts.
void draw_leaf(
    const ScenePictures& scene,
    oa_ref32 device,
    const Picture& frame,
    PicturePoint at,
    bool shadow,
    bool fade,
    uint32_t alpha
) {
    constexpr uint8_t fan_frame = 4;
    constexpr uint8_t keyed_frame = 5;
    constexpr uint8_t special = 255;
    constexpr int32_t overlay_state = 8;
    constexpr int32_t triangle_fan = 6;
    constexpr int32_t texture_stage = 1;
    constexpr int32_t alpha_blend = 27;
    constexpr int32_t filter = 21;
    constexpr int32_t source_blend = 19;
    constexpr int32_t destination_blend = 20;
    constexpr int32_t source_alpha = 5;
    constexpr int32_t inverse_alpha = 6;
    constexpr int32_t one = 2;
    constexpr int32_t nearest = 1;
    constexpr int32_t linear = 2;
    if (!frame.after_child_draw_mode)
        not_implemented("scene picture binding");
    const auto* binding = reinterpret_cast<const PictureTexture*>(
        require_hook(scene.access.resolve, "scene texture", not_implemented)(
            scene.access.context, frame.after_child_draw_mode
        )
    );
    if (!binding || binding->width <= 0 || binding->height <= 0)
        not_implemented("scene texture dimensions");
    const auto& draw = scene.draw;
    const PicturePoint origin{
        static_cast<int32_t>(uint32_t(at.x) - frame.origin_x),
        static_cast<int32_t>(uint32_t(at.y) - frame.origin_y)
    };
    const auto corners = [&](uint32_t colour) {
        const auto left = static_cast<float>(origin.x);
        return picture_quad(
            left,
            static_cast<float>(origin.y),
            left + frame.width,
            static_cast<float>(double(origin.y) + frame.height),
            colour,
            static_cast<float>(double(frame.width) / binding->width),
            static_cast<float>(double(frame.height) / binding->height)
        );
    };
    if (frame.encoding == fan_frame) {
        const auto stage = [&](int32_t property, uint32_t value) {
            require_hook(draw.bind, "scene picture property", not_implemented)(
                draw.context, device, property, value
            );
        };
        stage(texture_stage, binding->handle);
        stage(alpha_blend, 1);
        stage(filter, nearest);
        stage(source_blend, source_alpha);
        stage(destination_blend, frame.child_draw_mode == special ? inverse_alpha : one);
        require_hook(draw.lines, "scene picture fan", not_implemented)(
            draw.context, device, triangle_fan, corners(white)
        );
        stage(filter, linear);
        stage(source_blend, source_alpha);
        stage(destination_blend, inverse_alpha);
        return;
    }
    const bool keyed = frame.encoding == keyed_frame;
    if (keyed) {
        require_hook(scene.key, "scene picture key", not_implemented)(draw.context, device, 0);
        shadow = shadow && frame.child_draw_mode != special;
        fade = false;
    }
    const auto state = require_hook(draw.set_state, "scene picture state", not_implemented);
    state(draw.context, device, overlay_state);
    state(draw.context, device, shadow ? half_state : (fade ? alpha_state : copy_state));
    const uint32_t colour = fade ? (alpha << 24) | 0xffffffu : white;
    if (!keyed && binding->source) {
        render_picture_tiles(
            draw, device, *binding, scene.tiles, origin, frame.width, frame.height, colour
        );
    } else {
        require_hook(draw.blit_sprite, "scene picture quad", not_implemented)(
            draw.context, device, binding->handle, corners(colour)
        );
    }
}
} // namespace

void ui_hud_draw_scene_node(
    const ScenePictures& scene,
    const Picture& frame,
    PicturePoint at,
    uint8_t shadow,
    int32_t fade,
    uint32_t alpha
) {
    const auto& draw = scene.draw;
    auto* context = draw.context;
    const auto holder = require_hook(draw.holder, "draw holder", not_implemented);
    const auto device =
        require_hook(draw.acquire, "acquire renderer", not_implemented)(context, holder(context));
    const bool fading = static_cast<uint8_t>(fade) != 0;
    if (frame.child_count) {
        if (!scene.access.resolve || !frame.data)
            not_implemented("scene picture layers");
        for (int32_t i = 0; i < frame.child_count; ++i) {
            const auto* child = scene.access.child(frame, i);
            if (!child)
                not_implemented("scene picture layer");
            if (child->child_draw_mode && !fading)
                shadow = 1;
            ui_hud_draw_scene_node(scene, *child, at, shadow, fade, alpha);
        }
    } else {
        draw_leaf(scene, device, frame, at, shadow != 0, fading, alpha);
    }
    require_hook(draw.leave, "release renderer", not_implemented)(context, holder(context));
}

void ui_hud_draw_cell_quad(const HandlerDrawHooks& draw, const PictureRect& rect, uint32_t colour) {
    const auto sample = picture_sample(
        static_cast<uint8_t>(colour >> 16),
        static_cast<uint8_t>(colour >> 8),
        static_cast<uint8_t>(colour),
        (colour >> 31) != 0
    );
    const auto quad = corners(rect.x1, rect.y1, rect.x2, rect.y2, white, 1);
    paint(draw, sample, std::nullopt, {&quad, 1});
}

void render_draw_marker_line(
    const HandlerDrawHooks& draw, PicturePoint from, PicturePoint to, uint32_t colour
) {
    constexpr int32_t texture_stage = 1;
    constexpr int32_t line_list = 2;
    auto* context = draw.context;
    const auto holder = require_hook(draw.holder, "draw holder", not_implemented);
    const auto device =
        require_hook(draw.acquire, "acquire renderer", not_implemented)(context, holder(context));
    const HandlerVertex vertices[2]{
        {float(from.x), float(from.y), 0, 1, colour, 0, 0, 0},
        {float(to.x), float(to.y), 0, 1, colour, 0, 0, 0}
    };
    begin_shape(draw, device);
    require_hook(draw.bind, "bind line texture", not_implemented)(
        context, device, texture_stage, 0
    );
    require_hook(draw.lines, "draw marker line", not_implemented)(
        context, device, line_list, std::span{vertices}
    );
    require_hook(draw.leave, "release renderer", not_implemented)(context, holder(context));
}

void GraphicsHandler::draw_frame(int32_t x, int32_t y, int32_t width, int32_t height) const {
    if (!record.open_flag)
        return;
    const auto left = static_cast<uint32_t>(x);
    const auto top = static_cast<uint32_t>(y);
    const auto right = left + static_cast<uint32_t>(width);
    const auto bottom = top + static_cast<uint32_t>(height);
    const HandlerQuad bands[] = {
        corners(left - border, top - border, right + border, top, white, 1),
        corners(left - border, top, left, bottom, white, 1),
        corners(right, top, right + border, bottom, white, 1),
        corners(left - border, bottom, right + border, bottom + border, white, 1)
    };
    paint(draw, grey, copy_state, bands);
}

void GraphicsHandler::fill_quad(int32_t x, int32_t y, int32_t width, int32_t height) const {
    const auto left = static_cast<uint32_t>(x);
    const auto top = static_cast<uint32_t>(y);
    const auto quad = corners(
        left,
        top,
        left + static_cast<uint32_t>(width),
        top + static_cast<uint32_t>(height),
        white,
        1
    );
    paint(draw, grey, copy_state, {&quad, 1});
}

KingdomsCursorHandler& CursorInterface::construct() {
    record.calls = tables.cursor_interface;
    auto data = payload<CursorData>(record);
    for (auto& slot : data.slots) {
        slot.frames.mark = 0;
        slot.frames.begin = slot.frames.end = slot.frames.capacity = 0;
    }
    data.images = 0;
    data.alternate_draw = 0;
    data.fallback = no_slot;
    data.active = no_slot;
    data.ticks_left = 0;
    record.calls = tables.cursor;
    for (auto& slot : data.slots) {
        slot.path = copy_name(buffers, "");
        slot.sequence = copy_name(buffers, "");
        slot.references = 0;
        slot.frame = 0;
    }
    publish(record, data);
    return record;
}

void CursorHandler::destroy() {
    record.calls = tables.cursor;
    auto data = payload<CursorData>(record);
    for (int32_t i = 0; i < cursor_slots; ++i) {
        if (data.slots[i].references)
            drop_frames(*this, data, i);
        auto& slot = data.slots[i];
        slot.frames.end = slot.frames.begin;
        buffers.release(slot.path);
        buffers.release(slot.sequence);
        slot.references = 0;
        slot.frame = 0;
    }
    for (int32_t i = cursor_slots; i > 0; --i) {
        auto& slot = data.slots[i - 1];
        buffers.release(slot.frames.begin);
        slot.frames.begin = slot.frames.end = slot.frames.capacity = 0;
    }
    publish(record, data);
    record.calls = tables.base;
}

int32_t CursorHandler::load(const char* path, const char* sequence) {
    if (!path || !sequence)
        return no_slot;
    auto data = payload<CursorData>(record);
    for (int32_t i = 0; i < cursor_slots; ++i) {
        auto& slot = data.slots[i];
        if (same_name(name_text(buffers, slot.path), path) &&
            same_name(name_text(buffers, slot.sequence), sequence)) {
            ++slot.references;
            publish(record, data);
            return i;
        }
    }
    int32_t index = 0;
    while (data.slots[index].references) {
        if (++index == cursor_slots)
            return no_slot;
    }
    auto& slot = data.slots[index];
    buffers.release(slot.path);
    slot.path = copy_name(buffers, path);
    buffers.release(slot.sequence);
    slot.sequence = copy_name(buffers, sequence);
    slot.references = 1;
    slot.frame = 0;
    publish(record, data);
    if (!data.images) {
        slot.frames = append(buffers, slot.frames, no_slot, "cursor frames");
        publish(record, data);
    } else {
        const int32_t count =
            require_hook(images.load_joined, "ImageHandler::load_joined", not_implemented)(
                images.context, data.images, path, sequence, 0
            );
        for (int32_t frame = 0; frame < count; ++frame) {
            data = payload<CursorData>(record);
            const int32_t id = require_hook(images.load, "ImageHandler::load", not_implemented)(
                images.context, data.images, path, sequence, frame, cursor_image_flags
            );
            data = payload<CursorData>(record);
            slot.frames = append(buffers, slot.frames, id, "cursor frames");
            publish(record, data);
        }
    }
    return index;
}

void CursorHandler::release(int32_t index) {
    auto data = payload<CursorData>(record);
    if (!live(data, index))
        return;
    auto& slot = data.slots[index];
    if (--slot.references == 0) {
        buffers.release(slot.path);
        slot.path = copy_name(buffers, "");
        buffers.release(slot.sequence);
        slot.sequence = copy_name(buffers, "");
        slot.frame = 0;
        drop_frames(*this, data, index);
    }
    publish(record, data);
}

void CursorHandler::add_ref(int32_t index) {
    auto data = payload<CursorData>(record);
    if (live(data, index)) {
        ++data.slots[index].references;
        publish(record, data);
    }
}

int32_t CursorHandler::read_entry(std::istream& input) {
    int32_t version{};
    char path[name_bytes]{};
    char sequence[name_bytes]{};
    if (!(input >> version) || !read_name(input, path) || !read_name(input, sequence))
        return no_slot;
    if (!path[0] || !sequence[0])
        return no_slot;
    return load(path, sequence);
}

void CursorHandler::write_entry(std::ostream& output, int32_t index) const {
    output << cursor_version << ' ';
    const auto data = payload<CursorData>(record);
    if (live(data, index)) {
        const auto slot = data.slots[index];
        const auto* path = name_text(buffers, slot.path);
        const auto* sequence = name_text(buffers, slot.sequence);
        output << std::strlen(path) << ' ' << path << ' ' << std::strlen(sequence) << ' '
               << sequence << ' ';
    } else {
        output << 0 << ' ' << 0 << ' ';
    }
    output << std::endl;
}

void CursorHandler::set_active(int32_t index) {
    auto data = payload<CursorData>(record);
    if (index == no_slot || live(data, index)) {
        data.active = index;
        publish(record, data);
    }
}

KingdomsBrushHandler& BrushHandler::construct() {
    auto list = payload<HandlerArray>(record);
    list.mark = 0;
    list.begin = list.end = list.capacity = 0;
    publish(record, list);
    record.calls = tables.brush;
    return record;
}

void BrushHandler::destroy() {
    record.calls = tables.brush;
    auto list = payload<HandlerArray>(record);
    list.end = list.begin;
    buffers.release(list.begin);
    list.begin = list.end = list.capacity = 0;
    publish(record, list);
    record.calls = tables.base;
}

int32_t BrushHandler::alloc_color(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
    if (!alpha)
        return no_slot;
    auto list = payload<HandlerArray>(record);
    const BrushColor color{red, green, blue, alpha, 0};
    const auto count = entries<BrushColor>(list);
    for (uint32_t i = 0; i < count; ++i) {
        if (entry<BrushColor>(buffers, list, i).available) {
            store(buffers, list, i, color);
            return static_cast<int32_t>(i);
        }
    }
    list = append(buffers, list, color, "brush colours");
    publish(record, list);
    return static_cast<int32_t>(count);
}

void BrushHandler::fill_rect(
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t index,
    bool half_blend,
    const HandlerDrawHooks& draw
) const {
    const auto color = color_at(*this, index);
    if (color.available)
        return;
    const auto sample = picture_sample(color.red, color.green, color.blue, true);
    const auto state = half_blend && color.alpha == half_opacity ? half_state : alpha_state;
    const uint32_t tint = (uint32_t{color.alpha} << 24) | (uint32_t{color.red} << 16) |
                          (uint32_t{color.green} << 8) | color.blue;
    const auto left = static_cast<uint32_t>(x);
    const auto top = static_cast<uint32_t>(y);
    const auto quad = corners(
        left, top, left + static_cast<uint32_t>(width), top + static_cast<uint32_t>(height), tint, 0
    );
    paint(draw, sample, state, {&quad, 1});
}

void BrushHandler::free_color(int32_t index) {
    auto color = color_at(*this, index);
    if (!color.available) {
        color.available = 1;
        store(buffers, payload<HandlerArray>(record), static_cast<uint32_t>(index), color);
    }
}

int32_t BrushHandler::read_color(std::istream& input) {
    int32_t version{};
    if (!(input >> version))
        return no_slot;
    BrushColor color{};
    if (version == numeric_version) {
        int32_t alpha{}, red{}, green{}, blue{};
        if (!(input >> alpha >> red >> green >> blue))
            return no_slot;
        const auto channel = [](int32_t value) {
            return static_cast<uint8_t>(std::clamp(value, 0, full_channel));
        };
        color = {channel(red), channel(green), channel(blue), channel(alpha), 0};
    } else if (version < numeric_version) {
        color.alpha = full_channel;
        if (version == byte_alpha_version)
            input >> color.alpha;
        if (!(input >> color.red >> color.green >> color.blue))
            return no_slot;
    }
    return alloc_color(color.red, color.green, color.blue, color.alpha);
}

void BrushHandler::write_color(std::ostream& output, int32_t index) const {
    output << numeric_version << ' ';
    const auto color = color_at(*this, index);
    output << int{color.alpha} << ' ' << int{color.red} << ' ' << int{color.green} << ' '
           << int{color.blue} << ' ' << std::endl;
}

} // namespace oa::kingdoms::present::core
