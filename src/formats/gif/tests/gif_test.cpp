// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/gif.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace oa::formats::gif;

/// One block of the test store, zeroed as the picture store's blocks are.
struct TestBlock {
    std::unique_ptr<uint8_t[]> data{};
    std::size_t size{};
};

/// The block store the reader writes through, with the picture store's
/// one-based references and zeroed blocks.
struct TestStore {
    mutable std::vector<TestBlock> blocks{};

    uint32_t allocate(std::size_t size) {
        TestBlock block;
        block.data = std::make_unique<uint8_t[]>(size);
        block.size = size;
        blocks.push_back(std::move(block));
        return static_cast<uint32_t>(blocks.size());
    }

    void release(uint32_t block) {
        if (block && block <= blocks.size())
            blocks[block - 1] = {};
    }

    std::span<uint8_t> bytes(uint32_t block) const {
        if (!block || block > blocks.size() || !blocks[block - 1].data)
            return {};
        return {blocks[block - 1].data.get(), blocks[block - 1].size};
    }

    Blocks gif_blocks() {
        return {
            this,
            [](void* user, std::size_t size) {
                return static_cast<TestStore*>(user)->allocate(size);
            },
            [](void* user, uint32_t block) { static_cast<TestStore*>(user)->release(block); },
            [](void* user, uint32_t block) { return static_cast<TestStore*>(user)->bytes(block); }
        };
    }
};

/// Packs a colour as the Kingdoms frame does: 1-5-5-5, bit 15 set when opaque.
uint16_t pack_test_sample(uint8_t red, uint8_t green, uint8_t blue, bool opaque) {
    const uint16_t packed =
        static_cast<uint16_t>(((red & 0xf8) << 7) | ((green & 0xf8) << 2) | (blue >> 3));
    return opaque ? static_cast<uint16_t>(packed | 0x8000) : packed;
}

inline constexpr uint64_t test_max_total_bytes = 4096ull * 4096 * 4;

#pragma pack(push, 1)

/// A picture under test, laid out as the Kingdoms picture that holds it.
struct TestGif {
    uint32_t calls{};
    uint32_t index{};
    uint8_t allocator{};
    uint8_t padding[3]{};
    uint32_t begin{};
    uint32_t end{};
    uint32_t limit{};
    Lzw decoder{};
    uint32_t stamp{};

    [[nodiscard]] uint32_t count() const noexcept { return frame_count({begin, end, limit}); }

    [[nodiscard]] Frame frame(TestStore& buffers, uint32_t position) {
        return frame_at(buffers.gif_blocks(), {begin, end, limit}, position);
    }

    [[nodiscard]] Frame frame(const TestStore& buffers, uint32_t position) const {
        // The store's blocks change only through its callbacks.
        return frame_at(
            const_cast<TestStore&>(buffers).gif_blocks(), {begin, end, limit}, position
        );
    }
};

#pragma pack(pop)

bool test_read_gif(TestGif& file, TestStore& buffers, std::istream& input) {
    Frames frames{file.begin, file.end, file.limit};
    const bool read = read_gif(
        file.decoder, frames, buffers.gif_blocks(), input, &pack_test_sample, test_max_total_bytes
    );
    file.begin = frames.begin;
    file.end = frames.end;
    file.limit = frames.limit;
    return read;
}

bool test_decode_image(
    TestGif& file,
    TestStore& buffers,
    std::istream& input,
    std::span<const Colour, colours> palette,
    const Descriptor& descriptor,
    const Screen& screen,
    const Control& control
) {
    Frames frames{file.begin, file.end, file.limit};
    const bool read = decode_image(
        file.decoder,
        frames,
        buffers.gif_blocks(),
        input,
        palette,
        descriptor,
        screen,
        control,
        &pack_test_sample,
        test_max_total_bytes
    );
    file.begin = frames.begin;
    file.end = frames.end;
    file.limit = frames.limit;
    return read;
}

bool test_read_text(TestStore& buffers, std::istream& input, Text& record) {
    return read_text(buffers.gif_blocks(), input, record);
}

bool test_read_comment(TestStore& buffers, std::istream& input, Comment& record) {
    return read_comment(buffers.gif_blocks(), input, record);
}

bool test_read_application(TestStore& buffers, std::istream& input, Application& record) {
    return read_application(buffers.gif_blocks(), input, record);
}

uint32_t test_read_subblocks(TestStore& buffers, std::istream& input) {
    return read_subblocks(buffers.gif_blocks(), input);
}

using Giffile = TestGif;
using GifScreen = Screen;
using GifDescriptor = Descriptor;
using GifControl = Control;
using GifText = Text;
using GifComment = Comment;
using GifApplication = Application;
using GifFrame = Frame;
using GifColour = Colour;
using GifLzw = Lzw;
using ImageBuffers = TestStore;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/formats/gif/tests/cases/gif_test.txt"
};

enum ApplicationBuffer : int8_t { application_target, application_payload, application_io };

struct ApplicationCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_target{};
    uint32_t io_size{};
    uint8_t io_data[17]{};
    uint8_t result{};
    /// Index into application_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into application_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplicationCalled : uint8_t { application_calls_reserve };

inline const auto& application_cases = reference_file.cases<ApplicationCase, 1>("application");
inline const auto& application_changes = reference_file.changes<22>("application");
inline const auto& application_calls = reference_file.calls<ApplicationCalled, 1, 1>("application");

enum BlocksBuffer : int8_t { blocks_first, blocks_second, blocks_io };

struct BlocksCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    uint32_t io_size{};
    uint8_t io_data[9]{};
    oa::test::Ref result{};
    /// Index into blocks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blocks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BlocksCalled : uint8_t { blocks_calls_reserve, blocks_calls_free_block };

inline const auto& blocks_cases = reference_file.cases<BlocksCase, 4>("blocks");
inline const auto& blocks_changes = reference_file.changes<31>("blocks");
inline const auto& blocks_calls = reference_file.calls<BlocksCalled, 1, 8>("blocks");

enum CommentBuffer : int8_t { comment_target, comment_payload, comment_io };

struct CommentCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_target{};
    uint32_t io_size{};
    uint8_t io_data[5]{};
    uint8_t result{};
    /// Index into comment_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into comment_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CommentCalled : uint8_t { comment_calls_reserve };

inline const auto& comment_cases = reference_file.cases<CommentCase, 1>("comment");
inline const auto& comment_changes = reference_file.changes<10>("comment");
inline const auto& comment_calls = reference_file.calls<CommentCalled, 1, 1>("comment");

enum ControlBuffer : int8_t { control_target, control_io };

struct ControlCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_target{};
    uint32_t io_size{};
    uint8_t io_data[5]{};
    uint8_t result{};
    /// Index into control_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& control_cases = reference_file.cases<ControlCase, 2>("control");
inline const auto& control_changes = reference_file.changes<10>("control");

enum CountedBuffer : int8_t { counted_state, counted_payload, counted_io };

struct CountedCase {
    oa::test::Ref arg_state{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_payload{};
    uint32_t io_size{};
    uint8_t io_data[5]{};
    int32_t result{};
    /// Index into counted_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& counted_cases = reference_file.cases<CountedCase, 3>("counted");
inline const auto& counted_changes = reference_file.changes<7>("counted");

enum DescriptorBuffer : int8_t { descriptor_target, descriptor_io };

struct DescriptorCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_target{};
    uint32_t io_size{};
    uint8_t io_data[21]{};
    uint8_t result{};
    /// Index into descriptor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& descriptor_cases = reference_file.cases<DescriptorCase, 2>("descriptor");
inline const auto& descriptor_changes = reference_file.changes<30>("descriptor");

enum ImageBuffer : int8_t {
    image_file,
    image_palette,
    image_descriptor,
    image_screen,
    image_control,
    image_frames,
    image_prior,
    image_samples,
    image_io
};

struct ImageCase {
    oa::test::Ref arg_file{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_palette{};
    oa::test::Ref arg_descriptor{};
    oa::test::Ref arg_screen{};
    oa::test::Ref arg_control{};
    uint32_t file_index{};
    oa::test::Ref file_begin{};
    oa::test::Ref file_end{};
    oa::test::Ref file_limit{};
    uint32_t file_stamp{};
    oa::test::Ref file_stack{};
    uint32_t file_size{};
    uint8_t palette_rgb[12]{};
    uint16_t descriptor_left{};
    uint16_t descriptor_top{};
    uint16_t descriptor_width{};
    uint16_t descriptor_height{};
    uint8_t descriptor_flags{};
    uint16_t screen_width{};
    uint16_t screen_height{};
    uint8_t screen_background{};
    uint8_t control_flags{};
    uint16_t control_delay{};
    uint8_t control_transparent{};
    oa::test::Ref frames_prev{};
    uint32_t io_size{};
    uint8_t io_data[17]{};
    uint8_t result{};
    /// Index into image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ImageCalled : uint8_t { image_calls_reserve };

inline const auto& image_cases = reference_file.cases<ImageCase, 12>("image");
inline const auto& image_changes = reference_file.changes<361>("image");
inline const auto& image_calls = reference_file.calls<ImageCalled, 1, 11>("image");

enum InitializeBuffer : int8_t { initialize_state };

struct InitializeCase {
    oa::test::Ref arg_state{};
    uint32_t object_id{};
    uint32_t minimum{};
    uint32_t state_last_prefix{};
    uint32_t state_first_suffix{};
    uint32_t state_last_suffix{};
    uint32_t state_next_suffix{};
    oa::test::Ref state_top{};
    int32_t state_cursor{};
    int32_t state_held{};
    uint32_t state_ended{};
    uint32_t state_size{};
    uint8_t state_flag{};
    uint32_t state_early_prefix{};
    uint32_t state_first{};
    uint32_t state_old{};
    /// Index into initialize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& initialize_cases = reference_file.cases<InitializeCase, 4>("initialize");
inline const auto& initialize_changes = reference_file.changes<328>("initialize");

enum PlainTextBuffer : int8_t { plain_text_target, plain_text_payload, plain_text_io };

struct PlainTextCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_target{};
    uint32_t io_size{};
    uint8_t io_data[18]{};
    uint8_t result{};
    /// Index into plain_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into plain_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlainTextCalled : uint8_t { plain_text_calls_reserve };

inline const auto& plain_text_cases = reference_file.cases<PlainTextCase, 1>("plain_text");
inline const auto& plain_text_changes = reference_file.changes<23>("plain_text");
inline const auto& plain_text_calls = reference_file.calls<PlainTextCalled, 1, 1>("plain_text");

enum ReadBitsBuffer : int8_t { read_bits_state, read_bits_io };

struct ReadBitsCase {
    oa::test::Ref arg_state{};
    oa::test::Ref arg_io{};
    uint32_t width{};
    int32_t state_cursor{};
    int32_t state_held{};
    uint32_t state_ended{};
    uint32_t state_size{};
    uint8_t state_buffer[6]{};
    uint32_t io_size{};
    uint8_t io_data[3]{};
    int32_t result{};
    /// Index into read_bits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& read_bits_cases = reference_file.cases<ReadBitsCase, 8>("read_bits");
inline const auto& read_bits_changes = reference_file.changes<27>("read_bits");

enum ReadGifBuffer : int8_t {
    read_gif_file,
    read_gif_samples,
    read_gif_frames,
    read_gif_more,
    read_gif_both,
    read_gif_text,
    read_gif_app,
    read_gif_plain,
    read_gif_io
};

struct ReadGifCase {
    oa::test::Ref arg_file{};
    oa::test::Ref arg_io{};
    uint32_t file_index{};
    oa::test::Ref file_begin{};
    oa::test::Ref file_end{};
    oa::test::Ref file_limit{};
    uint32_t file_stamp{};
    oa::test::Ref file_stack{};
    uint32_t file_size{};
    uint32_t io_size{};
    uint8_t io_data[73]{};
    uint8_t result{};
    /// Index into read_gif_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_gif_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadGifCalled : uint8_t { read_gif_calls_reserve, read_gif_calls_free_block };

inline const auto& read_gif_cases = reference_file.cases<ReadGifCase, 9>("read_gif");
inline const auto& read_gif_changes = reference_file.changes<156>("read_gif");
inline const auto& read_gif_calls = reference_file.calls<ReadGifCalled, 1, 18>("read_gif");

enum ScreenBuffer : int8_t { screen_target, screen_io };

struct ScreenCase {
    uint32_t object_id{};
    oa::test::Ref arg_io{};
    oa::test::Ref arg_target{};
    uint32_t io_size{};
    uint8_t io_data[25]{};
    uint8_t result{};
    /// Index into screen_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& screen_cases = reference_file.cases<ScreenCase, 3>("screen");
inline const auto& screen_changes = reference_file.changes<57>("screen");

enum SymbolBuffer : int8_t { symbol_state, symbol_io };

struct SymbolCase {
    oa::test::Ref arg_state{};
    oa::test::Ref arg_io{};
    uint32_t zero{};
    uint32_t code_size{};
    uint32_t state_last_prefix{};
    uint32_t state_last_suffix{};
    oa::test::Ref state_top{};
    int32_t state_cursor{};
    int32_t state_held{};
    uint32_t state_ended{};
    uint32_t state_size{};
    uint8_t state_flag{};
    uint32_t state_first_call{};
    uint32_t state_width{};
    uint32_t state_minimum{};
    uint32_t state_next_code{};
    uint32_t state_limit{};
    uint32_t state_first{};
    uint32_t state_old{};
    uint32_t state_clear{};
    uint32_t state_end{};
    uint32_t state_symbols[8]{};
    uint32_t state_prefixes[8]{};
    uint32_t state_stack[3]{};
    uint32_t state_codes{};
    uint32_t io_size{};
    uint8_t io_data[6]{};
    int32_t result{};
    /// Index into symbol_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& symbol_cases = reference_file.cases<SymbolCase, 17>("symbol");
inline const auto& symbol_changes = reference_file.changes<96>("symbol");

/// Replays the changed bytes over the case's starting record, keeping every other byte.
template <typename T>
void overlay(T& record, const auto& test, const auto& changes, int buffer) {
    auto* bytes = reinterpret_cast<uint8_t*>(&record);
    for (uint32_t i = 0; i < test.change_count; ++i) {
        const auto change = changes[test.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof record);
            if (change.offset < sizeof record)
                bytes[change.offset] = change.value;
        }
    }
}

template <typename T>
void check_record(const T& actual, const T& expected) {
    const auto* a = reinterpret_cast<const uint8_t*>(&actual);
    const auto* b = reinterpret_cast<const uint8_t*>(&expected);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        if (a[i] != b[i]) {
            std::fprintf(
                stderr, "record byte %zu is %u, expected %u\n", i, unsigned(a[i]), unsigned(b[i])
            );
            OA_CHECK(a[i] == b[i]);
            break;
        }
    }
}

template <typename T>
T filled(uint8_t value = 0xa5) {
    T result{};
    std::fill_n(reinterpret_cast<uint8_t*>(&result), sizeof result, value);
    return result;
}

std::istringstream stream_for(const auto& test) {
    return std::istringstream(
        std::string(reinterpret_cast<const char*>(test.io_data), test.io_size)
    );
}

template <typename Record>
void check_fields(const auto& cases, const auto& changes, auto read) {
    for (const auto& test : cases) {
        auto input = stream_for(test);
        auto record = filled<Record>();
        auto expected = record;
        overlay(expected, test, changes, test.arg_target.buffer);
        OA_CHECK(static_cast<uint8_t>(read(input, record)) == test.result);
        check_record(record, expected);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
    }
}

template <typename Record>
void check_extension(const auto& cases, const auto& changes, const auto& calls, auto read) {
    for (const auto& test : cases) {
        ImageBuffers buffers;
        auto input = stream_for(test);
        auto record = filled<Record>();
        auto expected = record;
        overlay(expected, test, changes, test.arg_target.buffer);
        OA_CHECK(static_cast<uint8_t>(read(buffers, input, record)) == test.result);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
        OA_CHECK(test.call_count == 1);
        const auto allocation = calls[test.first_call];
        auto payload = filled<std::array<uint8_t, 10>>();
        overlay(payload, test, changes, allocation.result.buffer);
        // The block includes one extra byte for the terminating zero.
        OA_CHECK(record.payload != 0 && expected.payload != 0);
        if (record.payload) {
            const auto data = buffers.bytes(record.payload);
            OA_CHECK(data.size() == static_cast<std::size_t>(allocation.arguments[0].offset) + 1);
            OA_CHECK(
                data.size() <= payload.size() &&
                std::equal(data.begin(), data.end(), payload.begin())
            );
        }
        expected.payload = record.payload;
        check_record(record, expected);
    }
}

void check_blocks() {
    for (const auto& test : blocks_cases) {
        ImageBuffers buffers;
        auto input = stream_for(test);
        const auto block = test_read_subblocks(buffers, input);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
        auto expected = filled<std::array<uint8_t, 15>>();
        overlay(expected, test, blocks_changes, test.result.buffer);
        OA_CHECK(block != 0);
        if (!block)
            continue;
        const auto data = buffers.bytes(block);
        for (uint32_t i = 0; i < test.call_count; ++i) {
            const auto call = blocks_calls[test.first_call + i];
            if (call.called == blocks_calls_free_block) {
                OA_CHECK(call.arguments[0].buffer == blocks_first);
                OA_CHECK(buffers.bytes(1).empty());
            } else if (call.result.buffer == test.result.buffer) {
                OA_CHECK(data.size() == static_cast<std::size_t>(call.arguments[0].offset) + 1);
            } else {
                auto first = filled<std::array<uint8_t, 10>>();
                overlay(first, test, blocks_changes, blocks_first);
                OA_CHECK(
                    std::equal(
                        first.begin(), first.begin() + call.arguments[0].offset, expected.begin()
                    )
                );
            }
        }
        OA_CHECK(
            data.size() <= expected.size() && std::equal(data.begin(), data.end(), expected.begin())
        );
    }
    for (const auto& test : counted_cases) {
        GifLzw state{};
        state.block_end = 0x71;
        auto expected = state;
        auto bytes = filled<std::array<uint8_t, 255>>();
        auto payload = bytes;
        overlay(expected, test, counted_changes, counted_state);
        overlay(payload, test, counted_changes, counted_payload);
        auto input = stream_for(test);
        OA_CHECK(read_counted_block(state, input, bytes) == test.result);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
        check_record(state, expected);
        OA_CHECK(bytes == payload);
    }
}

void set_window(GifLzw& state, const auto& test) {
    state.cursor = test.state_cursor;
    state.held = test.state_held;
    state.ended = test.state_ended;
    state.size = test.state_size;
}

void check_dictionary() {
    for (const auto& test : initialize_cases) {
        GifLzw state{};
        set_window(state, test);
        state.prefix[4095] = static_cast<int32_t>(test.state_last_prefix);
        state.prefix[3] = static_cast<int32_t>(test.state_early_prefix);
        state.suffix[0] = static_cast<int32_t>(test.state_first_suffix);
        state.suffix[4] = static_cast<int32_t>(test.state_next_suffix);
        state.suffix[4095] = static_cast<int32_t>(test.state_last_suffix);
        state.top = static_cast<uint32_t>(test.state_top.offset);
        state.block_end = test.state_flag;
        state.first = static_cast<int32_t>(test.state_first);
        state.old = static_cast<int32_t>(test.state_old);
        auto expected = state;
        overlay(expected, test, initialize_changes, initialize_state);
        init_lzw(state, test.minimum);
        check_record(state, expected);
    }
    for (const auto& test : read_bits_cases) {
        GifLzw state{};
        set_window(state, test);
        std::memcpy(state.buffer, test.state_buffer, sizeof test.state_buffer);
        auto expected = state;
        overlay(expected, test, read_bits_changes, read_bits_state);
        auto input = stream_for(test);
        OA_CHECK(read_bits(state, input, test.width) == test.result);
        check_record(state, expected);
    }
    for (const auto& test : symbol_cases) {
        GifLzw state{};
        set_window(state, test);
        state.prefix[4095] = static_cast<int32_t>(test.state_last_prefix);
        state.suffix[4095] = static_cast<int32_t>(test.state_last_suffix);
        state.top = static_cast<uint32_t>(test.state_top.offset);
        state.block_end = test.state_flag;
        state.first_call = test.state_first_call;
        state.width = test.state_width;
        state.minimum = test.state_minimum;
        state.next_code = test.state_next_code;
        state.limit = test.state_limit;
        state.first = static_cast<int32_t>(test.state_first);
        state.old = static_cast<int32_t>(test.state_old);
        state.clear = static_cast<int32_t>(test.state_clear);
        state.end = static_cast<int32_t>(test.state_end);
        for (unsigned i = 0; i < 8; ++i) {
            state.suffix[i] = static_cast<int32_t>(test.state_symbols[i]);
            state.prefix[i] = static_cast<int32_t>(test.state_prefixes[i]);
        }
        for (unsigned i = 0; i < 3; ++i)
            state.stack[i] = static_cast<int32_t>(test.state_stack[i]);
        std::memcpy(state.buffer, &test.state_codes, sizeof test.state_codes);
        auto expected = state;
        overlay(expected, test, symbol_changes, symbol_state);
        auto input = stream_for(test);
        OA_CHECK(decode_lzw(state, input) == test.result);
        check_record(state, expected);
        OA_CHECK(input.tellg() == (test.io_size == 6 ? 6 : 0));
    }
}

void check_samples(
    const ImageBuffers& buffers,
    GifFrame actual,
    GifFrame expected,
    const auto& test,
    const auto& changes,
    int buffer,
    std::size_t size
) {
    OA_CHECK(expected.samples != 0 && actual.samples != 0);
    if (!actual.samples)
        return;
    expected.samples = actual.samples;
    check_record(actual, expected);
    std::array<uint8_t, 40> pixels{};
    overlay(pixels, test, changes, buffer);
    const auto bytes = buffers.bytes(actual.samples);
    OA_CHECK(bytes.size() == size);
    OA_CHECK(
        bytes.size() <= pixels.size() && std::equal(bytes.begin(), bytes.end(), pixels.begin())
    );
}

void check_images() {
    for (const auto& test : image_cases) {
        ImageBuffers buffers;
        Giffile file{};
        file.decoder.top = static_cast<uint32_t>(test.file_stack.offset) - 24;
        file.decoder.size = test.file_size;
        if (test.io_data[0] == 12) {
            for (int i = 0; i < 4096; ++i)
                file.decoder.suffix[i] = i;
        }
        file.begin = buffers.allocate(32);
        file.end = file.begin + static_cast<uint32_t>(test.file_end.offset);
        file.limit = file.begin + static_cast<uint32_t>(test.file_limit.offset);
        GifFrame previous{test.screen_height, test.screen_width, buffers.allocate(40), 0};
        auto prior = buffers.bytes(previous.samples);
        std::fill(prior.begin(), prior.end(), uint8_t{0x53});
        std::memcpy(buffers.bytes(file.begin).data(), &previous, 16);
        auto expected = file;
        expected.end -= expected.begin;
        overlay(expected, test, image_changes, image_file);
        expected.end += expected.begin;
        GifScreen screen{};
        screen.width = test.screen_width;
        screen.height = test.screen_height;
        screen.background = test.screen_background;
        GifDescriptor descriptor{
            0,
            test.descriptor_left,
            test.descriptor_top,
            test.descriptor_width,
            test.descriptor_height,
            test.descriptor_flags
        };
        GifControl control{
            0, 0, 0, test.control_flags, test.control_delay, test.control_transparent
        };
        GifColour palette[256]{};
        for (unsigned i = 0; i < 4; ++i) {
            const auto* rgb = test.palette_rgb + 3 * i;
            palette[i] = {rgb[0], rgb[1], rgb[2]};
        }
        auto input = stream_for(test);
        OA_CHECK(
            static_cast<uint8_t>(
                test_decode_image(file, buffers, input, palette, descriptor, screen, control)
            ) == test.result
        );
        check_record(file, expected);
        if (test.call_count) {
            const auto allocation = image_calls[test.first_call];
            OA_CHECK(test.call_count == 1 && allocation.result.buffer == image_samples);
            std::array<GifFrame, 2> frames{};
            overlay(frames, test, image_changes, image_frames);
            const auto position = static_cast<uint32_t>(test.file_end.offset / 16);
            if (position)
                check_record(file.frame(buffers, 0), previous);
            check_samples(
                buffers,
                file.frame(buffers, position),
                frames[position],
                test,
                image_changes,
                image_samples,
                static_cast<std::size_t>(allocation.arguments[0].offset)
            );
        }
    }
}

void check_streams() {
    for (const auto& test : read_gif_cases) {
        ImageBuffers buffers;
        Giffile file{};
        file.decoder.top = static_cast<uint32_t>(test.file_stack.offset) - 24;
        file.decoder.size = test.file_size;
        auto expected = file;
        overlay(expected, test, read_gif_changes, read_gif_file);
        auto input = stream_for(test);
        OA_CHECK(static_cast<uint8_t>(test_read_gif(file, buffers, input)) == test.result);
        // Relocate the frame range to the picture store's block handle.
        OA_CHECK((file.begin != 0) == (expected.begin != 0));
        expected.end = expected.end - expected.begin + file.begin;
        expected.limit = expected.limit - expected.begin + file.begin;
        expected.begin = file.begin;
        check_record(file, expected);
        std::array<GifFrame, 2> frames{};
        std::array<GifFrame, 2> grown{};
        overlay(frames, test, read_gif_changes, read_gif_frames);
        overlay(grown, test, read_gif_changes, read_gif_both);
        for (uint32_t i = 0; i < test.call_count; ++i) {
            const auto call = read_gif_calls[test.first_call + i];
            if (call.called == read_gif_calls_free_block) {
                if (call.arguments[0].buffer == read_gif_frames) {
                    check_record(frames[0], grown[0]);
                    OA_CHECK(buffers.bytes(2).empty());
                }
                continue;
            }
            const auto size = static_cast<std::size_t>(call.arguments[0].offset);
            const int buffer = call.result.buffer;
            if (buffer == read_gif_samples || buffer == read_gif_more) {
                const unsigned position = buffer == read_gif_samples ? 0 : 1;
                check_samples(
                    buffers,
                    file.frame(buffers, position),
                    position ? grown[1] : frames[0],
                    test,
                    read_gif_changes,
                    buffer,
                    size
                );
            } else if (buffer == read_gif_frames || buffer == read_gif_both) {
                if (i + 2 == test.call_count && file.begin)
                    OA_CHECK(buffers.bytes(file.begin).size() == size);
            } else {
                // Read each extension separately to inspect the temporary payload.
                std::array<uint8_t, 8> payload{};
                overlay(payload, test, read_gif_changes, buffer);
                auto fields = stream_for(test);
                GifScreen header{};
                OA_CHECK(read_screen(fields, header));
                uint32_t block = 0;
                while (!block && fields.get() == '!') {
                    const auto label = fields.get();
                    int selected = -1;
                    if (label == 254) {
                        GifComment record{};
                        OA_CHECK(test_read_comment(buffers, fields, record));
                        selected = read_gif_text;
                        block = record.payload;
                    } else if (label == 255) {
                        GifApplication record{};
                        OA_CHECK(test_read_application(buffers, fields, record));
                        selected = read_gif_app;
                        block = record.payload;
                    } else {
                        GifText record{};
                        OA_CHECK(test_read_text(buffers, fields, record));
                        selected = read_gif_plain;
                        block = record.payload;
                    }
                    if (selected != buffer)
                        block = 0;
                }
                OA_CHECK(block != 0);
                if (block) {
                    const auto data = buffers.bytes(block);
                    OA_CHECK(data.size() == size + 1);
                    OA_CHECK(
                        data.size() <= payload.size() &&
                        std::equal(data.begin(), data.end(), payload.begin())
                    );
                }
            }
        }
    }
}

void check_guards() {
    TestStore store;
    OA_CHECK(frame_count({0, 0, 0}) == 0);
    OA_CHECK(frame_count({10, 42, 42}) == 2);
    OA_CHECK(frame_at(store.gif_blocks(), {0, 0, 0}, 0).samples == 0);
    const auto range_block = store.allocate(16);
    Frames one{range_block, range_block + 16, range_block + 16};
    OA_CHECK(frame_at(store.gif_blocks(), one, 1).samples == 0);
    Frame stored{2, 3, 99, 7};
    std::memcpy(store.bytes(range_block).data(), &stored, sizeof stored);
    OA_CHECK(frame_at(store.gif_blocks(), one, 0).samples == 99);

    Screen screen{};
    screen.width = 0x1234;
    std::istringstream short_word(std::string("GIF89a\x78", 7));
    OA_CHECK(!read_screen(short_word, screen));
    OA_CHECK(screen.width == 0x1278);

    Lzw bits{};
    bits.cursor = -1;
    bits.held = 100;
    bits.size = 2;
    std::istringstream no_input;
    OA_CHECK(read_bits(bits, no_input, 1) == -1);
    // A cursor still inside the held window, but past the byte buffer, is refused
    // before any bit is taken. A negative cursor is a different refusal.
    bits.cursor = static_cast<int32_t>(sizeof bits.buffer * 8);
    bits.held = 100000;
    OA_CHECK(read_bits(bits, no_input, 1) == -1);

    Lzw bad_top{};
    bad_top.first_call = 0;
    bad_top.top = 0;
    bad_top.width = 3;
    bad_top.clear = 4;
    bad_top.end = 5;
    bad_top.next_code = 6;
    bad_top.limit = 8;
    bad_top.held = 100;
    bad_top.size = 2;
    bad_top.buffer[0] = 5;
    OA_CHECK(decode_lzw(bad_top, no_input) == -1);
    // An aligned pointer just past the stack is the same refusal. The bytes
    // after the stack are the code buffer, which must not be read as a symbol.
    bad_top.top = static_cast<uint32_t>(offsetof(Lzw, top) + sizeof(int32_t));
    OA_CHECK(decode_lzw(bad_top, no_input) == -1);

    // A dictionary entry whose suffix is 256 returns 256 from the stack on
    // the third symbol; the image must stop there and leave the sample zero.
    TestStore buffers;
    Giffile file{};
    file.decoder.suffix[5] = 256;
    Screen wide{};
    wide.width = 3;
    wide.height = 1;
    Descriptor descriptor{0, 0, 0, 3, 1, 0};
    Control control{};
    std::array<Colour, 512> backing{};
    backing[256] = {255, 0, 0};
    std::span<const Colour, colours> palette(backing.data(), colours);
    std::istringstream image(std::string("\x02\x01\x29\x00", 4));
    OA_CHECK(test_decode_image(file, buffers, image, palette, descriptor, wide, control));
    OA_CHECK(file.count() == 1);
    if (file.count()) {
        const auto samples = buffers.bytes(file.frame(buffers, 0).samples);
        OA_CHECK(samples.size() == 6);
        if (samples.size() == 6) {
            uint16_t third{};
            std::memcpy(&third, samples.data() + 4, 2);
            OA_CHECK(third == 0);
        }
    }

    // Minimum code size 8 makes each code nine bits, and the first symbol
    // starts at bit 16. 256 is the clear code and is swallowed. 257 is the
    // end code, returned before the end-code path, and it is past the palette,
    // so the image stops and the only sample stays clear.
    TestStore high_store;
    Giffile high{};
    Screen one_screen{};
    one_screen.width = 1;
    one_screen.height = 1;
    Descriptor one_pixel{0, 0, 0, 1, 1, 0};
    Control no_control{};
    std::array<Colour, 512> wide_palette{};
    wide_palette[257] = {255, 0, 0};
    std::span<const Colour, colours> high_palette(wide_palette.data(), colours);
    std::istringstream high_code(std::string("\x08\x02\x01\x01\x00", 5));
    OA_CHECK(test_decode_image(
        high, high_store, high_code, high_palette, one_pixel, one_screen, no_control
    ));
    OA_CHECK(high.count() == 1);
    if (high.count()) {
        const auto samples = high_store.bytes(high.frame(high_store, 0).samples);
        OA_CHECK(samples.size() == 2);
        if (samples.size() == 2) {
            uint16_t pixel{};
            std::memcpy(&pixel, samples.data(), 2);
            OA_CHECK(pixel == 0);
        }
    }
}

void check_short_input() {
    ImageBuffers buffers;
    Giffile file{};
    std::istringstream empty;
    OA_CHECK(!test_read_gif(file, buffers, empty));
    GifDescriptor descriptor{};
    GifScreen screen{};
    GifControl control{};
    GifText text{};
    GifComment comment{};
    GifApplication app{};
    std::istringstream short_table(std::string(8, '\0') + "\x80\x01");
    OA_CHECK(!read_descriptor(short_table, descriptor));
    std::istringstream short_control("abc");
    OA_CHECK(!read_control(short_control, control));
    std::istringstream short_comment(
        "\x04"
        "ab"
    );
    OA_CHECK(!test_read_comment(buffers, short_comment, comment));
    OA_CHECK(!test_read_text(buffers, empty, text));
    OA_CHECK(test_read_application(buffers, empty, app));
    uint8_t data[255]{};
    std::istringstream short_block("\x03x");
    OA_CHECK(read_counted_block(file.decoder, short_block, data) == -1);
    auto accept = [&](uint16_t width, uint16_t height, uint8_t minimum) {
        screen.width = width;
        screen.height = height;
        std::istringstream input(std::string(1, static_cast<char>(minimum)));
        return test_decode_image(file, buffers, input, screen.palette, descriptor, screen, control);
    };
    descriptor.width = 0;
    descriptor.height = 1;
    OA_CHECK(!accept(2, 2, 2));
    descriptor.width = 2;
    descriptor.height = 0;
    OA_CHECK(!accept(2, 2, 2));
    descriptor.height = 2;
    OA_CHECK(!accept(1, 2, 2));
    OA_CHECK(!accept(2, 1, 2));
    OA_CHECK(!accept(65535, 65535, 2));
    OA_CHECK(!accept(2, 2, 13));
    OA_CHECK(!file.begin);
}

} // namespace

int main() {
    check_fields<GifScreen>(screen_cases, screen_changes, read_screen);
    check_fields<GifDescriptor>(descriptor_cases, descriptor_changes, read_descriptor);
    check_fields<GifControl>(control_cases, control_changes, read_control);
    check_extension<GifText>(
        plain_text_cases, plain_text_changes, plain_text_calls, test_read_text
    );
    check_extension<GifComment>(comment_cases, comment_changes, comment_calls, test_read_comment);
    check_extension<GifApplication>(
        application_cases, application_changes, application_calls, test_read_application
    );
    check_blocks();
    check_dictionary();
    check_images();
    check_streams();
    check_short_input();
    check_guards();
    return oa::test::check_exit_status();
}
