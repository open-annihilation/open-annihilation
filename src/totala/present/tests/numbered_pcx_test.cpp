// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The numbered screenshots: the number that follows the highest one listed,
// the path, and the bytes of the picture.

#include "synthetic_input.hpp"

#include "oa/present/numbered_pcx.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using namespace oa::present;
using namespace oa::present::test;
using oa::PaletteEntry;

// The numbered writer takes the highest SHOTnnnn already listed, whatever
// the case of the extension, and writes one past it.
struct NumberedFiles {
    std::vector<std::string> listed;
    std::string pattern;
    std::string opened;
    MemoryWriter writer;
};

void test_numbered_pcx() {
    NumberedFiles files;
    files.listed = {"SHOT0003.pcx", "SHOT0012.PCX", "SHOTabc.pcx", "SHO.pcx", "SHOT0009.pcx"};
    NumberedFileHost host{};
    host.context = &files;
    host.list =
        [](void* context, const char* pattern, void (*visit)(void*, const char*), void* user) {
            auto& state = *static_cast<NumberedFiles*>(context);
            state.pattern = pattern;
            for (const auto& name : state.listed)
                visit(user, name.c_str());
        };
    host.open = [](void* context, const char* path, ByteStream* stream) {
        auto& state = *static_cast<NumberedFiles*>(context);
        state.opened = path;
        *stream = memory_writer_stream(state.writer);
        return true;
    };
    DisplayContext display{};
    for (int i = 0; i < OA_PALETTE_COLORS; ++i)
        display.palette.entries[i] = PaletteEntry{static_cast<uint8_t>(i), 1, 2, 0};
    SurfaceBuffer frame = create_surface(4, 3);
    for (std::size_t i = 0; i < frame.pixels.size(); ++i)
        frame.pixels[i] = static_cast<uint8_t>(i * 17);
    display.active_surface = &frame.surface;

    CHECK(!save_numbered_pcx(display, "OUT\\screenshots", "SHOT", host));
    CHECK(files.opened.empty() && files.pattern.empty());

    display.use_active_surface = 1;
    CHECK(save_numbered_pcx(display, "OUT\\screenshots", "SHOT", host));
    CHECK(files.pattern == "OUT\\screenshots\\SHOT*.pcx");
    CHECK(files.opened == "OUT\\screenshots\\SHOT0013.pcx");
    MemoryWriter expected;
    auto expected_stream = memory_writer_stream(expected);
    CHECK(save_pcx_surface(expected_stream, display.palette, frame.surface) == PcxStatus::ok);
    CHECK(files.writer.bytes == expected.bytes);

    files.listed.clear();
    CHECK(save_numbered_pcx(display, "MOVIE001\\", "FRAM", host));
    CHECK(files.opened == "MOVIE001\\FRAM0001.pcx");
    CHECK(save_numbered_pcx(display, "", "FRAM", host));
    CHECK(files.opened == "FRAM0001.pcx");

    // A folder deeper than any of the game's path fields is kept whole.
    std::string deep = "C:";
    for (int depth = 0; depth < 6; ++depth)
        deep += "\\" + std::string(99, static_cast<char>('a' + depth));
    CHECK(save_numbered_pcx(display, deep.c_str(), "SHOT", host));
    CHECK(files.pattern == deep + "\\SHOT*.pcx");
    CHECK(files.opened == deep + "\\SHOT0001.pcx");
}

} // namespace

int main() {
    test_numbered_pcx();
    return finish();
}
