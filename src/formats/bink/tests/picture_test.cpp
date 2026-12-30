// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Bink f picture that is all zeros is a blank frame: every plane sample is
// 0, and the painted pixel is blue 0, green 154, red 0, with a zero byte.
// Short and ill-formed files are refused.

#include "oa/formats/bink.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

namespace bink = oa::formats::bink;

void put32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value >> 16));
    out.push_back(static_cast<uint8_t>(value >> 24));
}

void put_header(
    std::vector<uint8_t>& out,
    char version,
    uint32_t frames,
    uint32_t largest,
    uint32_t width,
    uint32_t height,
    uint32_t flags,
    uint32_t tracks
) {
    out.push_back(static_cast<uint8_t>('B'));
    out.push_back(static_cast<uint8_t>('I'));
    out.push_back(static_cast<uint8_t>('K'));
    out.push_back(static_cast<uint8_t>(version));
    put32(out, 0);
    put32(out, frames);
    put32(out, largest);
    put32(out, frames);
    put32(out, width);
    put32(out, height);
    put32(out, 1);
    put32(out, 1);
    put32(out, flags);
    put32(out, tracks);
}

std::vector<uint8_t> blank_movie(
    uint32_t frames,
    uint32_t tracks,
    uint32_t width = 8,
    uint32_t height = 8,
    bool empty_payload = false
) {
    std::vector<uint8_t> out;
    constexpr uint32_t kPacket = 512;
    put_header(out, 'f', frames, kPacket + 8, width, height, 0, tracks);
    if (tracks != 0) {
        put32(out, 0);
        put32(out, 0);
        put32(out, 0);
    }
    const uint32_t data_at = static_cast<uint32_t>(out.size()) + (frames + 1) * 4;
    const uint32_t payload = empty_payload ? 0 : 4;
    const uint32_t packet = tracks == 0 ? kPacket : 4 + payload + kPacket;
    uint32_t cursor = data_at;
    for (uint32_t frame = 0; frame < frames; ++frame) {
        put32(out, cursor);
        cursor += packet;
    }
    put32(out, cursor);
    out.resize(cursor, 0);
    if (tracks != 0 && payload != 0) {
        for (uint32_t frame = 0; frame < frames; ++frame) {
            const uint32_t at = data_at + frame * packet;
            out[at] = static_cast<uint8_t>(payload);
        }
    }
    return out;
}

void expect_blank(const bink::Frame& frame) {
    OA_CHECK(frame.width == 8);
    OA_CHECK(frame.height == 8);
    OA_CHECK(frame.stride == 32);
    OA_CHECK(frame.pixels.size() == 8U * 8U * 4U);
    if (frame.pixels.size() != 256)
        return;
    for (size_t pixel = 0; pixel < 64; ++pixel) {
        OA_CHECK(frame.pixels[pixel * 4] == 0);
        OA_CHECK(frame.pixels[pixel * 4 + 1] == 154);
        OA_CHECK(frame.pixels[pixel * 4 + 2] == 0);
        OA_CHECK(frame.pixels[pixel * 4 + 3] == 0);
    }
}

} // namespace

int main() {
    bink::Reader reader;
    bink::Frame frame;
    OA_CHECK(bink::Reader::open({}, reader) == bink::Error::not_bink);
    const uint8_t nope[] = {1, 2, 3, 4};
    OA_CHECK(bink::Reader::open(nope, reader) == bink::Error::not_bink);

    std::vector<uint8_t> other;
    put_header(other, 'i', 1, 16, 8, 8, 0, 0);
    OA_CHECK(bink::Reader::open(other, reader) == bink::Error::unsupported);

    std::vector<uint8_t> short_header;
    put_header(short_header, 'f', 1, 16, 8, 8, 0, 0);
    short_header.resize(20);
    OA_CHECK(bink::Reader::open(short_header, reader) == bink::Error::truncated);

    std::vector<uint8_t> flagged;
    put_header(flagged, 'f', 1, 16, 8, 8, 1, 0);
    OA_CHECK(bink::Reader::open(flagged, reader) == bink::Error::unsupported);

    std::vector<uint8_t> wide;
    put_header(wide, 'f', 1, 16, 8000, 8, 0, 0);
    OA_CHECK(bink::Reader::open(wide, reader) == bink::Error::limits);

    std::vector<uint8_t> no_index;
    put_header(no_index, 'f', 1, 16, 8, 8, 0, 0);
    OA_CHECK(bink::Reader::open(no_index, reader) == bink::Error::truncated);

    const std::vector<uint8_t> blank = blank_movie(1, 0);
    OA_CHECK(bink::Reader::open(blank, reader) == bink::Error::none);
    OA_CHECK(reader.movie().width == 8);
    OA_CHECK(reader.movie().height == 8);
    OA_CHECK(reader.movie().frame_count == 1);
    OA_CHECK(reader.movie().audio_track_count == 0);
    OA_CHECK(reader.decode(0, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(reader.decode(0, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(reader.decode(1, frame) == bink::Error::bad_frame);

    const std::vector<uint8_t> with_sound = blank_movie(1, 1);
    bink::Reader sound;
    OA_CHECK(bink::Reader::open(with_sound, sound) == bink::Error::none);
    OA_CHECK(sound.movie().audio_track_count == 1);
    OA_CHECK(sound.decode(0, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(frame.sound.size() == 1);
    OA_CHECK(frame.sound[0].samples.empty());
    OA_CHECK(frame.sound[0].rate == 0);
    OA_CHECK(frame.sound[0].channels == 1);

    const std::vector<uint8_t> quiet = blank_movie(2, 1, 8, 8, true);
    bink::Reader quiet_reader;
    OA_CHECK(bink::Reader::open(quiet, quiet_reader) == bink::Error::none);
    OA_CHECK(quiet_reader.decode(0, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(frame.sound.size() == 1);
    OA_CHECK(frame.sound[0].samples.empty());
    OA_CHECK(quiet_reader.decode(1, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(frame.sound[0].samples.empty());

    std::vector<uint8_t> broken = with_sound;
    const uint32_t sound_at = 44 + 12 + 8;
    broken[sound_at] = 8;
    broken[sound_at + 4] = 100;
    bink::Reader broken_reader;
    OA_CHECK(bink::Reader::open(broken, broken_reader) == bink::Error::none);
    OA_CHECK(broken_reader.decode(0, frame) == bink::Error::bad_frame);

    const std::vector<uint8_t> two = blank_movie(2, 0);
    bink::Reader sequence;
    OA_CHECK(bink::Reader::open(two, sequence) == bink::Error::none);
    OA_CHECK(sequence.decode(0, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(sequence.decode(1, frame) == bink::Error::none);
    expect_blank(frame);
    OA_CHECK(sequence.blocks().kinds[0] > 0);

    std::vector<uint8_t> backwards = blank;
    backwards[44] = 80;
    backwards[45] = 0;
    backwards[46] = 0;
    backwards[47] = 0;
    backwards[48] = 0;
    backwards[49] = 0;
    backwards[50] = 0;
    backwards[51] = 0;
    bink::Reader reversed;
    OA_CHECK(bink::Reader::open(backwards, reversed) == bink::Error::none);
    OA_CHECK(reversed.decode(0, frame) == bink::Error::bad_frame);

    std::vector<uint8_t> past = blank;
    past[48] = 0xFF;
    past[49] = 0xFF;
    bink::Reader missing;
    OA_CHECK(bink::Reader::open(past, missing) == bink::Error::none);
    OA_CHECK(missing.decode(0, frame) == bink::Error::truncated);

    std::vector<uint8_t> huge;
    put_header(huge, 'f', 1, 16, 4096, 4096, 0, 0);
    huge.resize(52);
    bink::Reader huge_reader;
    OA_CHECK(bink::Reader::open(huge, huge_reader) == bink::Error::limits);

    std::vector<uint8_t> wider;
    put_header(wider, 'f', 1, 16, 641, 8, 0, 0);
    OA_CHECK(bink::Reader::open(wider, huge_reader) == bink::Error::limits);

    const std::vector<uint8_t> shipped = blank_movie(1, 0, 640, 480);
    bink::Reader shipped_reader;
    OA_CHECK(bink::Reader::open(shipped, shipped_reader) == bink::Error::none);
    OA_CHECK(shipped_reader.decode(0, frame) == bink::Error::none);
    OA_CHECK(frame.width == 640);
    OA_CHECK(frame.height == 480);
    OA_CHECK(frame.pixels.size() == 640U * 480U * 4U);

    struct Memory {
        const std::vector<uint8_t>* bytes = nullptr;
    };

    const auto read_memory = [](void* context, uint64_t offset, std::span<uint8_t> destination) {
        const Memory* memory = static_cast<const Memory*>(context);
        if (offset + destination.size() > memory->bytes->size())
            return false;
        std::memcpy(destination.data(), memory->bytes->data() + offset, destination.size());
        return true;
    };
    Memory memory{&blank};
    bink::Reader streamed;
    OA_CHECK(bink::Reader::open(read_memory, &memory, blank.size(), streamed) == bink::Error::none);
    bink::Frame streamed_frame;
    OA_CHECK(streamed.decode(0, streamed_frame) == bink::Error::none);
    bink::Frame from_span;
    OA_CHECK(reader.decode(0, from_span) == bink::Error::none);
    OA_CHECK(streamed_frame.pixels == from_span.pixels);

    const std::vector<uint8_t> two_again = blank_movie(2, 0);
    bink::Reader skipped;
    bink::Frame skipped_frame;
    OA_CHECK(bink::Reader::open(two_again, skipped) == bink::Error::none);
    OA_CHECK(skipped.decode(1, skipped_frame) == bink::Error::none);
    bink::Reader stepped;
    bink::Frame stepped_frame;
    OA_CHECK(bink::Reader::open(two_again, stepped) == bink::Error::none);
    OA_CHECK(stepped.decode(0, stepped_frame) == bink::Error::none);
    OA_CHECK(stepped.decode(1, stepped_frame) == bink::Error::none);
    OA_CHECK(skipped_frame.pixels == stepped_frame.pixels);
    OA_CHECK(skipped.blocks().kinds == stepped.blocks().kinds);

    std::vector<uint8_t> cut = blank;
    cut.resize(bink::kPieceBytes + 64, 0);
    const uint32_t declared = static_cast<uint32_t>(cut.size() - 8);
    cut[4] = static_cast<uint8_t>(declared);
    cut[5] = static_cast<uint8_t>(declared >> 8);
    cut[6] = static_cast<uint8_t>(declared >> 16);
    cut[7] = static_cast<uint8_t>(declared >> 24);
    const std::span<const uint8_t> views[] = {
        std::span<const uint8_t>(cut.data(), bink::kPieceBytes),
        std::span<const uint8_t>(cut.data() + bink::kPieceBytes, cut.size() - bink::kPieceBytes),
    };
    std::vector<uint8_t> joined;
    OA_CHECK(bink::join(views, joined) == bink::Error::none);
    OA_CHECK(joined == cut);
    const std::span<const uint8_t> all(cut);
    const std::span<const uint8_t> uneven[] = {
        all.first(3), all.subspan(3, 2), all.subspan(5, cut.size() - 6), all.last(1)
    };
    joined.clear();
    OA_CHECK(bink::join(uneven, joined) == bink::Error::none);
    OA_CHECK(joined == cut);
    OA_CHECK(bink::join(std::span(uneven).first(2), joined) == bink::Error::not_bink);
    OA_CHECK(joined == cut);
    const std::span<const uint8_t> header[] = {all.first(8)};
    OA_CHECK(bink::join(header, joined) == bink::Error::truncated);
    OA_CHECK(joined == cut);
    const std::span<const uint8_t> short_piece[] = {
        std::span<const uint8_t>(cut.data(), 32),
        std::span<const uint8_t>(cut.data() + 32, 32),
    };
    OA_CHECK(bink::join(short_piece, joined) == bink::Error::truncated);
    OA_CHECK(joined == cut);

    return oa::test::check_exit_status();
}
