// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Texture formats and limits, and rectangle reads.
#include "oa/kingdoms/present/core.hpp"
#include "oa/present/drawing/bitmap.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/software_textures_test.txt"};

// clang-format on

struct TextureLimitCase {
    int32_t query{};
    int32_t result{};
};

inline const auto& texture_limit_cases =
    reference_file.cases<TextureLimitCase, 15>("texture_limit");

/// Checks the texture capabilities the software renderer reports.
void check_texture_limits() {
    for (const auto& c : texture_limit_cases)
        OA_CHECK(SoftwareBackend::query_value(c.query) == c.result);
}

// clang-format off
enum TextureBuildBuffer : int8_t { texture_build_texture, texture_build_source, texture_build_owned };

struct TextureBuildCase {
    oa::test::Ref texture_ref{};
    oa::test::Ref source_ref{};
    uint32_t format{};
    uint32_t width{};
    uint32_t height{};
    uint32_t palette{};
    uint8_t copy_pixels{};
    uint8_t source_samples[18]{};
    oa::test::Ref result{};
    /// Index into texture_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into texture_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TextureBuildCalled : uint8_t { texture_build_calls_make_texture };

inline const auto& texture_build_cases = reference_file.cases<TextureBuildCase, 14>("texture_build");
inline const auto& texture_build_changes = reference_file.changes<434>("texture_build");
inline const auto& texture_build_calls = reference_file.calls<TextureBuildCalled, 2, 12>("texture_build");

enum TexturePaletteBuffer : int8_t { texture_palette_texture };

struct TexturePaletteCase {
    oa::test::Ref texture_ref{};
    uint32_t palette{};
    /// Index into texture_palette_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& texture_palette_cases = reference_file.cases<TexturePaletteCase, 3>("texture_palette");
inline const auto& texture_palette_changes = reference_file.changes<12>("texture_palette");

enum TextureReleaseBuffer : int8_t { texture_release_texture };

struct TextureReleaseCase {
    oa::test::Ref texture_ref{};
    uint32_t texture_samples{};
    uint32_t texture_indices{};
    uint8_t texture_owner{};
    /// Index into texture_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TextureReleaseCalled : uint8_t { texture_release_calls_free_texture };

inline const auto& texture_release_cases = reference_file.cases<TextureReleaseCase, 5>("texture_release");
inline const auto& texture_release_calls = reference_file.calls<TextureReleaseCalled, 1, 4>("texture_release");

// clang-format on

/// Supplies the two planes and records which references the renderer used.
struct TexturePlanes {
    static constexpr oa_ref32 source = 0x38001100;
    static constexpr oa_ref32 owned = 0x38001200;
    uint8_t input[18]{};
    const uint8_t* output{};
    uint32_t registrations{};
    uint32_t releases{};

    static uint8_t* resolve(void* context, oa_ref32 reference) {
        auto& planes = *static_cast<TexturePlanes*>(context);
        if (reference == owned) {
            ++planes.releases;
            return const_cast<uint8_t*>(planes.output);
        }
        OA_CHECK(reference == source);
        return planes.input;
    }

    static oa_ref32 refer(void* context, const void* pixels) {
        auto& planes = *static_cast<TexturePlanes*>(context);
        planes.output = static_cast<const uint8_t*>(pixels);
        ++planes.registrations;
        return owned;
    }
};

/// Compares each texture and all bytes of its copy, including the last partial group.
void check_texture_builds() {
    for (const auto& c : texture_build_cases) {
        TexturePlanes planes{};
        std::memcpy(planes.input, c.source_samples, sizeof(planes.input));
        const PictureAccess access{&planes, TexturePlanes::resolve, TexturePlanes::refer};
        uint8_t expected[25];
        std::memset(expected, 0xa5, sizeof(expected));
        SoftwareTexture texture{};
        std::memcpy(&texture, expected, sizeof(texture));
        uint8_t samples[18]{};
        for (const auto& change :
             std::span(texture_build_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == texture_build_texture)
                expected[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == texture_build_owned);
                samples[change.offset] = change.value;
            }
        }

        OA_CHECK(c.source_ref.buffer == texture_build_source && c.source_ref.offset == 0);
        const auto& result = render_build_texture(
            texture,
            access,
            TexturePlanes::source,
            c.format,
            c.width,
            c.height,
            c.palette,
            c.copy_pixels
        );
        const std::unique_ptr<const uint8_t[]> output(planes.output);
        OA_CHECK(c.result.buffer == texture_build_texture && c.result.offset == 0);
        OA_CHECK(&result == &texture);
        OA_CHECK(std::memcmp(&texture, expected, sizeof(expected)) == 0);
        OA_CHECK(std::memcmp(planes.input, c.source_samples, sizeof(planes.input)) == 0);
        OA_CHECK(planes.registrations == c.call_count);
        for (const auto& call :
             std::span(texture_build_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.called == texture_build_calls_make_texture);
            OA_CHECK(call.argument_count == 2 && call.arguments[0].buffer == -3);
            OA_CHECK(call.result.buffer == texture_build_owned && call.result.offset == 0);
            OA_CHECK(output != nullptr);
            const auto bytes = static_cast<std::size_t>(call.arguments[1].offset);
            if (output)
                OA_CHECK(std::memcmp(output.get(), samples, bytes) == 0);
        }

        // Use the same samples through the display's texture operations.
        TexturePlanes store{};
        std::memcpy(store.input, c.source_samples, sizeof(store.input));
        KingdomsSoftwareBackend record{};
        present::surface::Frame frame{1, 1};
        ImageBuffers buffers{};
        TextureCounts counts{};
        SoftwareBackend backend{record, frame, buffers, counts};
        backend.hooks.pixels = {&store, TexturePlanes::resolve, TexturePlanes::refer};
        auto handle = c.copy_pixels ? backend.track_create(
                                          int32_t(c.format),
                                          int32_t(c.width),
                                          int32_t(c.height),
                                          TexturePlanes::source,
                                          0,
                                          c.palette
                                      )
                                    : backend.bind_surface(
                                          int32_t(c.format),
                                          int32_t(c.width),
                                          int32_t(c.height),
                                          TexturePlanes::source,
                                          c.palette
                                      );
        OA_CHECK(std::memcmp(buffers.bytes(handle).data(), expected, sizeof(expected)) == 0);
        OA_CHECK(store.registrations == c.call_count);
        if (store.output) {
            const auto& call = texture_build_calls[c.first_call];
            const auto bytes = static_cast<std::size_t>(call.arguments[1].offset);
            OA_CHECK(std::memcmp(store.output, samples, bytes) == 0);
        }
        backend.release_surface(handle);
        OA_CHECK(handle == 0 && store.releases == c.call_count);
    }
}

/// Returns each owned plane for deletion in the order the renderer requests it.
struct TextureReleases {
    std::unique_ptr<uint8_t[]> indices = std::make_unique<uint8_t[]>(1);
    std::unique_ptr<uint8_t[]> samples = std::make_unique<uint8_t[]>(2);
    std::vector<oa_ref32> references{};

    static uint8_t* resolve(void* context, oa_ref32 reference) {
        auto& releases = *static_cast<TextureReleases*>(context);
        releases.references.push_back(reference);
        if (reference == 23)
            return releases.indices.release();
        OA_CHECK(reference == 54);
        return releases.samples.release();
    }
};

void check_textures() {
    check_texture_builds();
    for (const auto& c : texture_release_cases) {
        TextureReleases releases{};
        const PictureAccess access{&releases, TextureReleases::resolve, nullptr};
        SoftwareTexture texture{};
        uint8_t initial[25];
        std::memset(initial, 0xa5, sizeof(initial));
        std::memcpy(&texture, initial, sizeof(texture));
        texture.indices = c.texture_indices;
        texture.samples = c.texture_samples;
        texture.owns_pixels = c.texture_owner;
        const auto before = texture;
        render_release_flagged_pair(texture, access);
        OA_CHECK(std::memcmp(&texture, &before, sizeof(texture)) == 0);
        OA_CHECK(releases.references.size() == c.call_count);
        const auto calls = std::span(texture_release_calls).subspan(c.first_call, c.call_count);
        for (std::size_t i = 0; i < calls.size() && i < releases.references.size(); ++i) {
            OA_CHECK(calls[i].called == texture_release_calls_free_texture);
            OA_CHECK(calls[i].argument_count == 1);
            OA_CHECK(releases.references[i] == calls[i].arguments[0].offset);
        }
    }
    for (const auto& c : texture_palette_cases) {
        uint8_t expected[25];
        std::memset(expected, 0xa5, sizeof(expected));
        SoftwareTexture texture{};
        std::memcpy(&texture, expected, sizeof(texture));
        for (const auto& change :
             std::span(texture_palette_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == texture_palette_texture);
            expected[change.offset] = change.value;
        }
        render_set_texture_palette(texture, c.palette);
        OA_CHECK(std::memcmp(&texture, expected, sizeof(expected)) == 0);
    }
}

enum BitmapOutputBuffer : int8_t {
    bitmap_output_draw,
    bitmap_output_source,
    bitmap_output_path,
    bitmap_output_line
};

struct BitmapOutputCase {
    oa::test::Ref draw_ref{};
    oa::test::Ref path_ref{};
    int32_t draw_width{};
    int32_t draw_height{};
    oa::test::Ref draw_frame{};
    uint16_t source_samples[16]{};
    uint32_t result{};
    /// Index into bitmap_output_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bitmap_output_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BitmapOutputCalled : uint8_t {
    bitmap_output_calls_open,
    bitmap_output_calls_write,
    bitmap_output_calls_tell,
    bitmap_output_calls_allocate,
    bitmap_output_calls_seek,
    bitmap_output_calls_release,
    bitmap_output_calls_close
};

inline const auto& bitmap_output_cases = reference_file.cases<BitmapOutputCase, 3>("bitmap_output");
inline const auto& bitmap_output_changes = reference_file.changes<21>("bitmap_output");
inline const auto& bitmap_output_calls =
    reference_file.calls<BitmapOutputCalled, 4, 26>("bitmap_output");

const std::vector<uint8_t> bitmap_files[] = {
    {0x42, 0x4d, 0x51, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00,
     0x28, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa8, 0x50,
     0xa8, 0x00, 0x20, 0x00, 0xe8, 0xf8, 0xf8, 0x00, 0xf8, 0x00, 0x00, 0x00, 0xf8, 0x50,
     0xa8, 0x50, 0x00, 0x00, 0x00, 0xf8, 0xf8, 0xf8, 0xf8, 0x00, 0x00},
    {0x42, 0x4d, 0x4e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00,
     0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8, 0x50, 0xa8, 0x50, 0xa8, 0x50, 0xa8, 0x00,
     0x20, 0x00, 0x00, 0x00, 0x00, 0xf8, 0xf8, 0xf8, 0xf8, 0x00, 0x00, 0x00, 0xf8, 0x00},
};

/// Checks the complete bitmap, including its file size and unpadded rows.
void check_bitmaps() {
    const auto folder = oa::test::make_scratch_directory("software-frame");
    size_t written = 0;
    for (const auto& c : bitmap_output_cases) {
        const auto calls = std::span(bitmap_output_calls).subspan(c.first_call, c.call_count);
        const auto path =
            calls.front().result.offset ? folder / "screen.bmp" : folder / "missing" / "screen.bmp";
        std::ofstream output(path, std::ios::binary);
        OA_CHECK(output.is_open() == (c.result != 0));
        if (!c.result) {
            OA_CHECK(!std::filesystem::exists(path));
            continue;
        }
        using namespace oa::present::drawing;
        const BitmapWriter<BitmapLayout::packed_bgr> writer{c.draw_width, c.draw_height};
        OA_CHECK(writer.begin(output));
        OA_CHECK(writer.rows(
            output,
            output.tellp(),
            {0, 0, c.draw_width, c.draw_height},
            c.source_samples,
            c.draw_width
        ));
        output.close();
        std::ifstream file(path, std::ios::binary);
        const std::vector<uint8_t> data(std::istreambuf_iterator<char>(file), {});
        OA_CHECK(data == bitmap_files[written]);
        ++written;
        size_t row_bytes = 0;
        for (const auto& call : calls) {
            if (call.called == bitmap_output_calls_allocate)
                row_bytes = static_cast<size_t>(call.arguments[0].offset);
        }
        std::vector<uint8_t> last_row(row_bytes, 0x99);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = bitmap_output_changes[c.first_change + i];
            last_row[change.offset] = change.value;
        }
        OA_CHECK(
            data.size() >= row_bytes &&
            std::equal(last_row.rbegin(), last_row.rend(), data.rbegin())
        );
    }
    std::filesystem::remove_all(folder);
}

/// Checks screenshots.
void check_rows() {
    check_bitmaps();
}

} // namespace

void check_software_textures() {
    check_texture_limits();
    check_textures();
    check_rows();
}
