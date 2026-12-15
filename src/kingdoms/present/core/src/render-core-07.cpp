// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Solid interface shapes and the lifetime of cursor animations and brush colours.
#include "oa/kingdoms/present/core.hpp"

#include <algorithm>
#include <cstring>
#include <istream>
#include <limits>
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

/// Requires the interface to supply every operation the current path needs.
template <class F>
F require(F fn, std::string_view name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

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
    return {
        {{x0, y0, 0, 1, colour, 0, 0, 0},
         {x1, y0, 0, 1, colour, 0, extent, 0},
         {x1, y1, 0, 1, colour, 0, extent, extent},
         {x0, y1, 0, 1, colour, 0, 0, extent}}
    };
}

/// Keeps a solid texture alive through all the quads of one draw.
void paint(
    const HandlerDrawHooks& draw, uint16_t sample, int32_t state, std::span<const HandlerQuad> quads
) {
    auto* context = draw.context;
    const auto holder = require(draw.holder, "draw holder");
    auto& current = holder(context);
    const auto device = require(draw.acquire, "acquire renderer")(context, current);
    const auto query = require(draw.query_value, "query_value");
    const int32_t width = query(context, device, texture_width);
    const int32_t height = query(context, device, texture_height);
    const int32_t area =
        static_cast<int32_t>(static_cast<uint32_t>(width) * static_cast<uint32_t>(height));
    {
        const std::vector<uint16_t> pixels(static_cast<uint32_t>(std::max(area, 0)), sample);
        auto handle = require(draw.bind_surface, "bind_surface")(
            context, device, direct_colour, width, height, pixels, 0
        );
        const auto blend = require(draw.set_state, "set_state");
        blend(context, device, state);
        for (const auto& quad : quads)
            require(draw.blit_sprite, "blit_sprite")(context, device, handle, quad);
        require(draw.release_surface, "release_surface")(context, device, handle);
        if (state != copy_state)
            blend(context, device, copy_state);
    }
    require(draw.leave, "release renderer")(context, holder(context));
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
            require(handler.images.release, "ImageHandler::release")(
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
        const int32_t count = require(images.load_joined, "ImageHandler::load_joined")(
            images.context, data.images, path, sequence, 0
        );
        for (int32_t frame = 0; frame < count; ++frame) {
            data = payload<CursorData>(record);
            const int32_t id = require(images.load, "ImageHandler::load")(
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
