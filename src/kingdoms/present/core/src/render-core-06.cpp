// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF playback, colour tables and variable-width dictionary codes.
#include "oa/kingdoms/present/core/render_core_06.hpp"

#include "oa/kingdoms/present/core/render_core_19.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_06() noexcept {
    return {};
}

bool imagefile::release(ImageBuffers& buffers, KingdomsStringObject path) {
    constexpr uint8_t private_name = 255;
    if (path.characters) {
        auto bytes = buffers.bytes(path.characters);
        if (bytes.front() == 0 || bytes.front() == private_name)
            buffers.release(path.characters);
        else
            --bytes.front();
    }
    return false;
}

Giffile* imagefile::construct(Giffile& file, oa_ref32 gif_calls) noexcept {
    file.index = 0;
    file.allocator = 0;
    file.begin = file.end = file.limit = 0;
    GifLzw& state = file.decoder;
    state.block_end = 0;
    state.first_call = 1;
    state.width = state.minimum = state.next_code = state.limit = 0;
    state.first = state.old = state.clear = state.end = 0;
    state.cursor = state.held = 0;
    state.ended = state.size = 0;
    file.stamp = 0;
    file.calls = gif_calls;
    return &file;
}

void Giffile::destroy(ImageBuffers& buffers, oa_ref32 gif_calls, oa_ref32 file_calls) {
    calls = gif_calls;
    clear(buffers);
    buffers.release(begin);
    begin = end = limit = 0;
    calls = file_calls;
}

uint32_t Giffile::count() const noexcept {
    return begin ? (end - begin) / sizeof(GifFrame) : 0;
}

GifFrame Giffile::frame(const ImageBuffers& buffers, uint32_t position) const {
    GifFrame result{};
    if (position < count())
        std::memcpy(
            &result, buffers.bytes(begin).data() + position * sizeof(GifFrame), sizeof result
        );
    return result;
}

void Giffile::clear(ImageBuffers& buffers) {
    index = 0;
    for (uint32_t i = 0; i < count(); ++i)
        buffers.release(frame(buffers, i).samples);
    end = begin;
}

bool Giffile::step_frame(const ImageBuffers& buffers, platform::ClockReading (*read_clock)()) {
    constexpr double milliseconds_per_second = 1000.0;
    constexpr uint32_t milliseconds_per_delay = 10;
    if (count() <= 1)
        return false;
    if (!read_clock) {
        std::fputs("GIF animation needs a clock\n", stderr);
        std::abort();
    }
    const double negative_time = platform::seconds(read_clock()) * -milliseconds_per_second;
    const auto elapsed = 0u - stamp - static_cast<uint32_t>(static_cast<int64_t>(negative_time));
    if (elapsed <= frame(buffers, index).delay * milliseconds_per_delay)
        return false;
    if (++index >= count())
        index = 0;
    const double now = platform::seconds(read_clock()) * milliseconds_per_second;
    stamp = static_cast<uint32_t>(static_cast<int64_t>(now));
    return true;
}

namespace {
constexpr uint8_t has_palette = 0x80;
constexpr uint8_t palette_exponent = 7;
constexpr uint8_t interlaced = 0x40;
constexpr uint8_t transparency = 1;
constexpr uint8_t disposal_mask = 0x1c;
constexpr uint32_t disposal_shift = 2;
constexpr uint32_t max_code_bits = 12;
constexpr oa_ref32 stack_base = offsetof(GifLzw, stack);
constexpr oa_ref32 stack_limit = offsetof(GifLzw, top);

/// Reads a byte and preserves the destination on a short read.
uint8_t octet(std::istream& input, uint8_t previous = 0) {
    input.read(reinterpret_cast<char*>(&previous), 1);
    return previous;
}

/// Reads a little-endian word, keeping any byte beyond the stream.
uint16_t word(std::istream& input, uint16_t previous) {
    uint8_t bytes[] = {static_cast<uint8_t>(previous), static_cast<uint8_t>(previous >> 8)};
    input.read(reinterpret_cast<char*>(bytes), 2);
    return static_cast<uint16_t>(bytes[0] | bytes[1] << 8);
}

/// Reads exactly the RGB triples selected by the size field.
bool read_palette(std::istream& input, uint8_t flags, GifColour* palette) {
    if (flags & has_palette) {
        const unsigned count = 1u << ((flags & palette_exponent) + 1);
        for (unsigned i = 0; i < count && input; ++i) {
            auto& entry = palette[i];
            entry.red = octet(input, entry.red);
            entry.green = octet(input, entry.green);
            entry.blue = octet(input, entry.blue);
        }
    }
    return !input.fail();
}
} // namespace

bool render_read_gif_screen(std::istream& input, GifScreen& record) {
    input.read(reinterpret_cast<char*>(record.signature), sizeof record.signature);
    input.read(reinterpret_cast<char*>(record.version), sizeof record.version);
    record.width = word(input, record.width);
    record.height = word(input, record.height);
    record.flags = octet(input, record.flags);
    record.background = octet(input, record.background);
    record.aspect = octet(input, record.aspect);
    return read_palette(input, record.flags, record.palette);
}

bool render_read_gif_descriptor(std::istream& input, GifDescriptor& record) {
    record.left = word(input, record.left);
    record.top = word(input, record.top);
    record.width = word(input, record.width);
    record.height = word(input, record.height);
    record.flags = octet(input, record.flags);
    return read_palette(input, record.flags, record.palette);
}

bool render_read_gif_control(std::istream& input, GifControl& record) {
    record.size = octet(input, record.size);
    record.flags = octet(input, record.flags);
    record.delay = word(input, record.delay);
    record.transparent = octet(input, record.transparent);
    return !input.fail();
}

oa_ref32 render_read_gif_subblocks(ImageBuffers& buffers, std::istream& input) {
    oa_ref32 block = 0;
    uint16_t used = 0;
    uint8_t size = octet(input);
    do {
        // Keep the count with the data and leave room for the final zero.
        const auto next = buffers.allocate(used + size + 2);
        auto bytes = buffers.bytes(next);
        if (block) {
            std::memcpy(bytes.data(), buffers.bytes(block).data(), used);
            buffers.release(block);
        }
        block = next;
        bytes[used] = size;
        const uint32_t end = used + 1u + size;
        for (uint32_t i = used + 1u; i < end; ++i)
            bytes[i] = octet(input);
        size = octet(input);
        if (!input) {
            buffers.release(block);
            return 0;
        }
        if (!size) {
            bytes[end] = 0;
            return block;
        }
        used = static_cast<uint16_t>(end);
    } while (true);
}

bool render_read_gif_text(ImageBuffers& buffers, std::istream& input, GifText& record) {
    record.size = octet(input, record.size);
    record.left = word(input, record.left);
    record.top = word(input, record.top);
    record.width = word(input, record.width);
    record.height = word(input, record.height);
    record.cell_width = octet(input, record.cell_width);
    record.cell_height = octet(input, record.cell_height);
    record.foreground = octet(input, record.foreground);
    record.background = octet(input, record.background);
    record.payload = render_read_gif_subblocks(buffers, input);
    if (!record.payload)
        return false;
    record.terminator = 0;
    return !input.fail();
}

bool render_read_gif_comment(ImageBuffers& buffers, std::istream& input, GifComment& record) {
    record.payload = render_read_gif_subblocks(buffers, input);
    if (!record.payload)
        return false;
    record.terminator = 0;
    return !input.fail();
}

bool render_read_gif_application(
    ImageBuffers& buffers, std::istream& input, GifApplication& record
) {
    record.size = octet(input, record.size);
    for (auto& byte : record.identifier)
        byte = octet(input, byte);
    for (auto& byte : record.authentication)
        byte = octet(input, byte);
    record.payload = render_read_gif_subblocks(buffers, input);
    if (!record.payload)
        return true;
    record.terminator = 0;
    return !input.fail();
}

namespace {
/// Restores the literal alphabet and resets the expansion stack. A clear
/// within an image also erases the rest of the suffix table.
void reset_dictionary(GifLzw& state, bool erase_suffixes) noexcept {
    state.width = state.minimum + 1;
    state.next_code = static_cast<uint32_t>(state.clear) + 2;
    state.limit = static_cast<uint32_t>(state.clear) * 2;
    for (uint32_t i = 0; i < gif_dictionary_entries; ++i) {
        state.prefix[i] = 0;
        if (static_cast<int32_t>(i) < state.clear)
            state.suffix[i] = static_cast<int32_t>(i);
        else if (erase_suffixes)
            state.suffix[i] = 0;
    }
    state.top = stack_base;
}
} // namespace

void render_init_lzw(GifLzw& state, uint32_t minimum) noexcept {
    state.block_end = 0;
    state.minimum = minimum;
    state.first_call = 1;
    state.cursor = state.held = 0;
    state.ended = 0;
    state.clear = static_cast<int32_t>(1u << (minimum & 31u));
    state.end = state.clear + 1;
    reset_dictionary(state, false);
}

int32_t render_read_counted_block(
    GifLzw& state, std::istream& input, std::span<uint8_t, gif_block_bytes> bytes
) {
    const uint8_t size = octet(input);
    if (!size)
        return -1;
    state.block_end = 0;
    input.read(reinterpret_cast<char*>(bytes.data()), size);
    return input.fail() ? -1 : size;
}

int32_t render_read_gif_bits(GifLzw& state, std::istream& input, uint32_t width) {
    constexpr uint32_t carry = 2;
    constexpr int32_t bits_per_byte = 8;
    if (width > max_code_bits + 1 || state.cursor < 0)
        return -1;
    if (static_cast<int64_t>(state.cursor) + width >= state.held) {
        if (state.ended || state.size > sizeof state.buffer)
            return -1;
        if (state.size >= carry) {
            state.buffer[0] = state.buffer[state.size - carry];
            state.buffer[1] = state.buffer[state.size - 1];
        } else {
            // The initial carry precedes the first code, which starts at bit 16.
            state.buffer[0] = static_cast<uint8_t>(state.top >> 16);
            state.buffer[1] = static_cast<uint8_t>(state.top >> 24);
        }
        auto data = std::span(state.buffer).subspan<carry, gif_block_bytes>();
        const auto count = static_cast<uint8_t>(render_read_counted_block(state, input, data));
        state.cursor = static_cast<int32_t>(
            static_cast<uint32_t>(state.cursor) + carry * bits_per_byte -
            static_cast<uint32_t>(state.held)
        );
        state.size = count + carry;
        state.held = static_cast<int32_t>(state.size) * bits_per_byte;
    }
    if (state.cursor < 0 ||
        static_cast<uint32_t>(state.cursor) + width > sizeof state.buffer * bits_per_byte)
        return -1;
    int32_t result = 0;
    for (uint32_t bit = 0; bit < width; ++bit) {
        const auto cursor = static_cast<uint32_t>(state.cursor) + bit;
        result |= ((state.buffer[cursor / bits_per_byte] >> (cursor % bits_per_byte)) & 1) << bit;
    }
    state.cursor += static_cast<int32_t>(width);
    return result;
}

int32_t render_decode_lzw(GifLzw& state, std::istream& input) {
    auto read_literal = [&] {
        state.old = render_read_gif_bits(state, input, state.width);
        state.first = state.old;
        return state.first;
    };
    if (state.first_call) {
        state.first_call = 0;
        while (read_literal() == state.clear) {
            if (!input)
                return -1;
        }
        return state.first;
    }
    auto pop = [&] {
        state.top -= sizeof(int32_t);
        return state.stack[(state.top - stack_base) / sizeof(int32_t)];
    };
    if (state.top < stack_base || state.top > stack_limit ||
        (state.top - stack_base) % sizeof(int32_t))
        return -1;
    if (state.top > stack_base)
        return pop();
    const auto incoming = render_read_gif_bits(state, input, state.width);
    if (incoming < 0)
        return incoming;
    if (incoming == state.clear) {
        reset_dictionary(state, true);
        return read_literal();
    }
    if (incoming == state.end) {
        if (!state.block_end) {
            uint8_t discard[gif_block_bytes]{};
            while (render_read_counted_block(state, input, discard) > 0) {
            }
        }
        return -2;
    }
    auto push = [&](int32_t symbol) {
        if (state.top == stack_limit)
            return false;
        state.stack[(state.top - stack_base) / sizeof(int32_t)] = symbol;
        state.top += sizeof(int32_t);
        return true;
    };
    int32_t code = incoming;
    if (static_cast<uint32_t>(code) >= state.next_code) {
        if (!push(state.first))
            return -1;
        code = state.old;
    }
    while (code >= state.clear) {
        if (static_cast<uint32_t>(code) >= gif_dictionary_entries || !push(state.suffix[code]))
            return -1;
        code = state.prefix[code];
    }
    if (code < 0 || static_cast<uint32_t>(code) >= gif_dictionary_entries)
        return -1;
    state.first = state.suffix[code];
    if (!push(state.first))
        return -1;
    if (state.next_code < gif_dictionary_entries) {
        state.prefix[state.next_code] = state.old;
        state.suffix[state.next_code] = state.first;
        ++state.next_code;
        if (state.next_code >= state.limit && state.limit < gif_dictionary_entries) {
            state.limit *= 2;
            ++state.width;
        }
    }
    state.old = incoming;
    return pop();
}

namespace {
/// Doubles the frame range when full. The references for end and limit
/// advance in bytes from the block's handle.
void append_frame(Giffile& file, ImageBuffers& buffers, GifFrame frame) {
    const uint32_t used = file.end - file.begin;
    if (file.end == file.limit) {
        const uint32_t capacity = used ? 2 * used : sizeof(GifFrame);
        const auto next = buffers.allocate(capacity);
        if (used)
            std::memcpy(buffers.bytes(next).data(), buffers.bytes(file.begin).data(), used);
        buffers.release(file.begin);
        file.begin = next;
        file.end = next + used;
        file.limit = next + capacity;
    }
    std::memcpy(buffers.bytes(file.begin).data() + used, &frame, sizeof frame);
    file.end += sizeof frame;
}

/// Sets the background colour for a restore-to-background frame.
uint16_t background_sample(GifColour rgb, bool keyed) {
    constexpr uint16_t transparent_key = 0x7c1f;
    constexpr uint16_t opaque = 0x8000;
    constexpr uint8_t channel_mask = 0xf8;
    constexpr unsigned background_shift = 7;
    const int shade = (rgb.red | rgb.green | rgb.blue) & channel_mask;
    return keyed ? transparent_key : static_cast<uint16_t>(opaque | (shade << background_shift));
}

/// Writes a screen sample without requiring aligned storage.
void store_sample(std::span<uint8_t> pixels, uint32_t index, uint16_t value) {
    std::memcpy(pixels.data() + index * sizeof value, &value, sizeof value);
}
} // namespace

bool render_decode_gif_image(
    Giffile& file,
    ImageBuffers& buffers,
    std::istream& input,
    std::span<const GifColour, gif_colours> palette,
    const GifDescriptor& descriptor,
    const GifScreen& screen,
    const GifControl& control
) {
    constexpr uint8_t retain = 1, background = 2, previous = 3;
    constexpr uint32_t steps[] = {8, 8, 4, 2};
    constexpr uint32_t restarts[] = {4, 2, 1};
    const uint8_t minimum = octet(input);
    if (!minimum || minimum > max_code_bits)
        return false;
    render_init_lzw(file.decoder, minimum);
    const uint32_t right = static_cast<uint32_t>(descriptor.left) + descriptor.width;
    const uint32_t bottom = static_cast<uint32_t>(descriptor.top) + descriptor.height;
    const uint32_t area = static_cast<uint32_t>(screen.width) * screen.height;
    // Each image owns a full screen even for a one-pixel change. Count
    // frame records too so tiny screens cannot exhaust the frame store.
    const uint64_t frame_bytes = static_cast<uint64_t>(area) * sizeof(uint16_t) + sizeof(GifFrame);
    if (!descriptor.width || !descriptor.height || right > screen.width || bottom > screen.height ||
        frame_bytes * (file.count() + 1) > formats::jpeg::max_pixel_bytes)
        return false;
    const uint32_t bytes = area * sizeof(uint16_t);
    const auto disposal = (control.flags & disposal_mask) >> disposal_shift;
    const bool keyed = (control.flags & transparency) != 0;
    const bool reuse = (disposal == retain || disposal == previous) && file.count();
    std::span<const uint8_t> prior;
    if (reuse) {
        prior = buffers.bytes(file.frame(buffers, file.count() - 1).samples);
        if (prior.size() < bytes)
            return false;
    }
    const auto block = buffers.allocate(bytes);
    const auto pixels = buffers.bytes(block);
    if (disposal == background) {
        const uint16_t fill = background_sample(
            palette[screen.background], keyed && screen.background == control.transparent
        );
        for (uint32_t i = 0; i < area; ++i)
            store_sample(pixels, i, fill);
    } else if (reuse) {
        std::memcpy(pixels.data(), prior.data(), bytes);
    }
    // ImageBuffers supplies zeroes for a first frame with no previous image.
    uint32_t x = descriptor.left;
    uint32_t y = descriptor.top;
    unsigned pass = 0;
    while (y < bottom) {
        const int32_t colour = render_decode_lzw(file.decoder, input);
        if (colour < 0 || static_cast<uint32_t>(colour) >= gif_colours)
            break;
        if (!keyed || colour != control.transparent) {
            const auto rgb = palette[static_cast<unsigned>(colour)];
            store_sample(
                pixels, screen.width * y + x, picture_sample(rgb.red, rgb.green, rgb.blue, true)
            );
        }
        if (++x != right)
            continue;
        x = descriptor.left;
        if (!(descriptor.flags & interlaced)) {
            ++y;
        } else {
            y += steps[pass];
            if (y >= bottom) {
                if (pass == std::size(restarts))
                    break;
                y = descriptor.top + restarts[pass++];
            }
        }
    }
    append_frame(file, buffers, {screen.height, screen.width, block, control.delay});
    (void)render_decode_lzw(file.decoder, input);
    return true;
}

bool render_read_gif(Giffile& file, ImageBuffers& buffers, std::istream& input) {
    constexpr uint8_t image = ',', extension = '!', trailer = ';';
    constexpr uint8_t text = 1, graphic_control = 0xf9, comment = 0xfe, application = 0xff;
    GifScreen screen{};
    GifDescriptor descriptor{};
    GifControl control{};
    if (!render_read_gif_screen(input, screen))
        return false;
    while (input) {
        const auto marker = octet(input);
        if (marker == trailer)
            return true;
        if (marker == image) {
            descriptor.separator = marker;
            if (!render_read_gif_descriptor(input, descriptor))
                return false;
            const auto& palette =
                (descriptor.flags & has_palette) ? descriptor.palette : screen.palette;
            if (!render_decode_gif_image(
                    file, buffers, input, palette, descriptor, screen, control
                ))
                return false;
            control.flags = 0;
            continue;
        }
        if (marker != extension)
            return false;
        const auto label = octet(input);
        switch (label) {
        case graphic_control:
            control.introducer = marker;
            control.label = label;
            if (!render_read_gif_control(input, control))
                return false;
            while (const auto size = octet(input)) {
                for (unsigned i = 0; i < size; ++i)
                    (void)octet(input);
            }
            break;
        case text: {
            GifText record{marker, label};
            if (!render_read_gif_text(buffers, input, record))
                return false;
            buffers.release(record.payload);
            break;
        }
        case comment: {
            GifComment record{marker, label};
            if (!render_read_gif_comment(buffers, input, record))
                return false;
            buffers.release(record.payload);
            break;
        }
        case application: {
            GifApplication record{marker, label};
            if (!render_read_gif_application(buffers, input, record))
                return false;
            buffers.release(record.payload);
            break;
        }
        }
    }
    return false;
}

} // namespace oa::kingdoms::present::core
