// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture storage, file reads, shared JPEG diagnostics and interface image claims.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms::present::core;
using oa::kingdoms::present::surface::Frame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/picture_files_test.txt"
};

enum ClaimSlotBuffer : int8_t { claim_slot_ui, claim_slot_surfaces };

struct ClaimSlotCase {
    const char* name{};
    oa::test::Ref owner{};
    uint32_t picture{};
    uint32_t flags{};
    uint32_t palette{};
    oa::test::Ref ui_surfaces{};
    uint32_t ui_images{};
    int32_t result{};
    /// Index into claim_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClaimSlotCalled : uint8_t { claim_slot_calls_store, claim_slot_calls_claim };

using ClaimSlotCall = oa::test::Call<ClaimSlotCalled, 3>;

inline const auto& claim_slot_cases = reference_file.cases<ClaimSlotCase, 5>("claim_slot");
inline const auto& claim_slot_calls = reference_file.calls<ClaimSlotCalled, 3, 7>("claim_slot");

enum LookupSlotBuffer : int8_t { lookup_slot_ui, lookup_slot_surfaces };

struct LookupSlotCase {
    const char* name{};
    oa::test::Ref owner{};
    uint32_t width{};
    uint32_t height{};
    uint32_t pixels{};
    uint32_t flags{};
    oa::test::Ref ui_surfaces{};
    uint32_t ui_images{};
    int32_t result{};
    /// Index into lookup_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LookupSlotCalled : uint8_t { lookup_slot_calls_store, lookup_slot_calls_claim };

using LookupSlotCall = oa::test::Call<LookupSlotCalled, 4>;

inline const auto& lookup_slot_cases = reference_file.cases<LookupSlotCase, 4>("lookup_slot");
inline const auto& lookup_slot_calls = reference_file.calls<LookupSlotCalled, 4, 7>("lookup_slot");

enum ReadSlotBuffer : int8_t { read_slot_ui };

struct ReadSlotCase {
    const char* name{};
    oa::test::Ref owner{};
    int32_t index{};
    oa::test::Ref ui_surfaces{};
    uint32_t ui_images{};
    uint32_t result{};
    /// Index into read_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadSlotCalled : uint8_t { read_slot_calls_read };

using ReadSlotCall = oa::test::Call<ReadSlotCalled, 2>;

inline const auto& read_slot_cases = reference_file.cases<ReadSlotCase, 4>("read_slot");
inline const auto& read_slot_calls = reference_file.calls<ReadSlotCalled, 2, 4>("read_slot");

/// Assigns the surface buffer a distinct reference in the interface.
uint32_t slot_argument(auto value) {
    return value.buffer < 0 ? static_cast<uint32_t>(value.offset)
                            : static_cast<uint32_t>(value.buffer) + 1;
}

/// Checks the exact order of the handler calls as well as both object references.
template <class Call, auto Operation>
struct SlotCalls {
    std::span<const Call> remaining;

    uint32_t take(decltype(Operation) operation, std::initializer_list<uint32_t> args) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty()) {
            return 0;
        }
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == operation);
        OA_CHECK(call.argument_count == args.size());
        if (call.argument_count == args.size()) {
            std::size_t i = 0;
            for (const auto value : args) {
                OA_CHECK(slot_argument(call.arguments[i++]) == value);
            }
        }
        return static_cast<uint32_t>(call.result.offset);
    }

    static int32_t store_frame(void* context, uint32_t surfaces, uint32_t frame, uint32_t palette) {
        return static_cast<int32_t>(static_cast<SlotCalls*>(context)->take(
            claim_slot_calls_store, {surfaces, frame, palette}
        ));
    }

    static int32_t store_pixels(
        void* context, uint32_t surfaces, uint32_t width, uint32_t height, uint32_t pixels
    ) {
        return static_cast<int32_t>(static_cast<SlotCalls*>(context)->take(
            lookup_slot_calls_store, {surfaces, width, height, pixels}
        ));
    }

    static int32_t claim(void* context, uint32_t images, int32_t surface, uint32_t flags) {
        return static_cast<int32_t>(static_cast<SlotCalls*>(context)->take(
            Operation, {images, static_cast<uint32_t>(surface), flags}
        ));
    }

    static uint32_t read(void* context, uint32_t images, int32_t index) {
        return static_cast<SlotCalls*>(context)->take(
            Operation, {images, static_cast<uint32_t>(index)}
        );
    }
};

void check_slots() {
    oa::kingdoms::KingdomsUi ui{};
    for (const auto& c : claim_slot_cases) {
        ui.firesurf = slot_argument(c.ui_surfaces);
        ui.image_handler = c.ui_images;
        SlotCalls<ClaimSlotCall, claim_slot_calls_claim> calls{
            std::span{claim_slot_calls}.subspan(c.first_call, c.call_count)
        };
        const ImageSlotHooks hooks{&calls, calls.store_frame, nullptr, calls.claim};
        OA_CHECK(render_claim_image_slot(ui, c.picture, c.flags, c.palette, hooks) == c.result);
        OA_CHECK(calls.remaining.empty());
    }
    for (const auto& c : lookup_slot_cases) {
        ui.firesurf = slot_argument(c.ui_surfaces);
        ui.image_handler = c.ui_images;
        SlotCalls<LookupSlotCall, lookup_slot_calls_claim> calls{
            std::span{lookup_slot_calls}.subspan(c.first_call, c.call_count)
        };
        const ImageSlotHooks hooks{&calls, nullptr, calls.store_pixels, calls.claim};
        OA_CHECK(
            render_claim_image_slot_from_lookup(ui, c.width, c.height, c.pixels, c.flags, hooks) ==
            c.result
        );
        OA_CHECK(calls.remaining.empty());
    }
    for (const auto& c : read_slot_cases) {
        ui.firesurf = slot_argument(c.ui_surfaces);
        ui.image_handler = c.ui_images;
        SlotCalls<ReadSlotCall, read_slot_calls_read> calls{
            std::span{read_slot_calls}.subspan(c.first_call, c.call_count)
        };
        const ImageSlotHooks hooks{&calls, nullptr, nullptr, nullptr, calls.read};
        OA_CHECK(render_read_image_slot_field(ui, c.index, hooks) == c.result);
        OA_CHECK(calls.remaining.empty());
    }
}

enum RenderJpegOpenFileBuffer : int8_t {
    render_jpeg_open_file_filename,
    render_jpeg_open_file_source,
    render_jpeg_open_file_colours,
    render_jpeg_open_file_scratch,
    render_jpeg_open_file_file
};

struct RenderJpegOpenFileCase {
    const char* name{};
    oa::test::Ref path{};
    oa::test::Ref pixels{};
    uint32_t width{};
    uint32_t height{};
    int32_t quality{};
    oa::test::Ref palette{};
    uint8_t source_pixels[18]{};
    uint8_t colours_first[6]{};
    uint8_t colours_last[3]{};
    int32_t result{};
    /// Index into render_jpeg_open_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RenderJpegOpenFileCalled : uint8_t {
    render_jpeg_open_file_calls_allocate,
    render_jpeg_open_file_calls_release,
    render_jpeg_open_file_calls_environment,
    render_jpeg_open_file_calls_open,
    render_jpeg_open_file_calls_error,
    render_jpeg_open_file_calls_write,
    render_jpeg_open_file_calls_flush,
    render_jpeg_open_file_calls_close
};

inline const auto& render_jpeg_open_file_cases =
    reference_file.cases<RenderJpegOpenFileCase, 3>("render_jpeg_open_file");
inline const auto& render_jpeg_open_file_calls =
    reference_file.calls<RenderJpegOpenFileCalled, 4, 68>("render_jpeg_open_file");

void check_writer() {
    // Digests of the entire files, including both quantisation tables.
    constexpr auto indexed = oa::base::sha256::parse_hex(
        "20aab23c684c5093e38a992bc7a3da709d4637767cbfaa7812aa0c38352af6db"
    );
    constexpr auto rgb = oa::base::sha256::parse_hex(
        "e7f4a43fb51fce27433bf3f41e32fcce2bf4cafd4f8f02eeef5a70cd254194ad"
    );
    const std::string filename =
        "oa-kingdoms-jpeg-" + std::to_string(std::random_device{}()) + ".jpg";
    for (const auto& c : render_jpeg_open_file_cases) {
        const bool has_palette = c.palette.buffer == render_jpeg_open_file_colours;
        uint8_t colours[768]{};
        std::copy_n(c.colours_first, 6, colours);
        std::copy_n(c.colours_last, 3, colours + 765);
        const auto pixels = std::span<const uint8_t>(c.source_pixels).first(has_palette ? 6 : 18);
        const std::span<const uint8_t> palette =
            has_palette ? std::span<const uint8_t>(colours) : std::span<const uint8_t>{};
        const auto calls =
            std::span(render_jpeg_open_file_calls).subspan(c.first_call, c.call_count);
        const bool bad_path = calls.back().called == render_jpeg_open_file_calls_error;
        const char* path = bad_path ? "." : filename.c_str();
        OA_CHECK(
            render_jpeg_open_file(path, pixels, c.width, c.height, c.quality, palette) == c.result
        );
        if (bad_path)
            continue;
        {
            std::ifstream in(path, std::ios::binary);
            OA_CHECK(in.good());
            const std::vector<uint8_t> bytes(
                (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
            );
            const auto write = std::find_if(calls.begin(), calls.end(), [](const auto& call) {
                return call.called == render_jpeg_open_file_calls_write;
            });
            OA_CHECK(write != calls.end());
            if (write != calls.end())
                OA_CHECK(bytes.size() == static_cast<std::size_t>(write->arguments[2].offset));
            OA_CHECK(oa::base::sha256::digest_of(bytes) == (has_palette ? indexed : rgb));
        }
        OA_CHECK(std::remove(path) == 0);
    }

    // Indexed input must have exactly one byte per pixel and a complete palette.
    const auto& indexed_case = render_jpeg_open_file_cases[0];
    const auto indices = std::span(indexed_case.source_pixels).first<6>();
    const uint8_t palette[768]{};
    OA_CHECK(render_jpeg_open_file(filename.c_str(), indices, 2, 2, 83, palette) == 0);
    OA_CHECK(render_jpeg_open_file(filename.c_str(), indices.first<5>(), 3, 2, 83, palette) == 0);
    OA_CHECK(
        render_jpeg_open_file(
            filename.c_str(), indices, 3, 2, 83, std::span(palette).first<767>()
        ) == 0
    );
    OA_CHECK(render_jpeg_open_file(filename.c_str(), indices, 3, 2, 83) == 0);
    OA_CHECK(std::remove(filename.c_str()) == 0);
}

enum LoadPictureFileBuffer : int8_t {
    load_picture_file_file,
    load_picture_file_table,
    load_picture_file_bytes,
    load_picture_file_decoded,
    load_picture_file_rgb,
    load_picture_file_samples
};

struct LoadPictureFileCase {
    const char* name{};
    oa::test::Ref file_ref{};
    uint32_t unused{};
    uint32_t path{};
    oa::test::Ref file_table{};
    uint32_t table_clear{};
    int32_t decoded_width{};
    int32_t decoded_height{};
    int32_t decoded_stride{};
    int32_t decoded_components{};
    oa::test::Ref decoded_rgb{};
    uint32_t result{};
    /// Index into load_picture_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// What the loader called, which this test does not read.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline const auto& load_picture_file_cases =
    reference_file.cases<LoadPictureFileCase, 2>("load_picture_file");
inline const auto& load_picture_file_changes = reference_file.changes<36>("load_picture_file");

// The decoded rows each recorded load was given: red, green, blue, rows
// load_picture_file_cases[].decoded_stride bytes apart.
const std::vector<uint8_t> kLoadedRows[2] = {
    {
        0xff, 0xff, 0xff, 0x07, 0x07, 0x07, 0x08, 0x08, 0x08, 0xf8, 0x00,
        0x00, 0x00, 0x00, 0xf8, 0x00, 0x00, 0x00, 0xf8, 0x00, 0xfe, 0x01,
        0x80, 0x7f, 0x3f, 0x10, 0xe0, 0xc0, 0xa0, 0x10, 0x10, 0x10,
    },
    {
        0x0f, 0x1f, 0x2f, 0x88, 0x90, 0xa0, 0xff, 0xfe, 0xfd, 0x11, 0x22,
        0x33, 0x44, 0x55, 0x66, 0x77, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5,
        0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf,
    },
};

// The rows of each recorded load, stored here, give the recorded samples.
void the_picture_is_stored_as_the_loader_stores_it() {
    for (int case_index = 0; case_index < 2; ++case_index) {
        const LoadPictureFileCase& recorded = load_picture_file_cases[case_index];
        OA_CHECK(recorded.result == 1u);
        OA_CHECK(recorded.decoded_components == 3);
        uint8_t samples[32];
        std::memset(samples, 0xa5, sizeof samples);
        for (uint32_t i = 0; i < recorded.change_count; ++i) {
            const oa::test::Change& change = load_picture_file_changes[recorded.first_change + i];
            if (change.buffer == load_picture_file_samples)
                samples[change.offset] = change.value;
        }
        const int32_t width = recorded.decoded_width;
        const int32_t height = recorded.decoded_height;

        Frame picture(width, height);
        store_picture(
            kLoadedRows[case_index].data(), width, height, recorded.decoded_stride, picture
        );
        // Rows wider than the picture keep their slack.
        Frame padded(width, height, width + 1);
        store_picture(
            kLoadedRows[case_index].data(), width, height, recorded.decoded_stride, padded
        );
        for (int32_t row = 0; row < height; ++row) {
            OA_CHECK(padded.pixels()[row * (width + 1) + width] == 0);
            for (int32_t column = 0; column < width; ++column)
                OA_CHECK(
                    padded.pixels()[row * (width + 1) + column] ==
                    picture.pixels()[row * width + column]
                );
        }
        uint8_t stored[32];
        std::memset(stored, 0xa5, sizeof stored);
        std::memcpy(stored, picture.pixels(), static_cast<std::size_t>(width * height) * 2U);
        OA_CHECK(std::memcmp(stored, samples, sizeof stored) == 0);
    }
    OA_CHECK(picture_sample(0xff, 0xff, 0xff, true) == 0xffff);
    OA_CHECK(picture_sample(0x07, 0x07, 0x07, true) == 0x8000);
    OA_CHECK(picture_sample(0x08, 0x08, 0x08, true) == 0x8421);
}

// A frame whose size is not the picture's ends the program and names both
// sizes, when only the width is wrong and when only the height is.
void a_picture_of_another_size_ends_the_program() {
    oa::test::expect_not_implemented("render_image_slot_dword", [] {
        (void)render_read_image_slot_field({}, 0, {});
    });
    const auto store = [](int32_t width, int32_t height) {
        return [width, height] {
            const std::vector<uint8_t> rgb(3 * 3 * 2, 0x80);
            Frame frame(width, height);
            store_picture(rgb.data(), 3, 2, 9, frame);
        };
    };
    oa::test::expect_abort(
        "a picture of 3 by 2 cannot be stored in a frame of 2 by 2\n", store(2, 2)
    );
    oa::test::expect_abort(
        "a picture of 3 by 2 cannot be stored in a frame of 3 by 3\n", store(3, 3)
    );
    oa::test::expect_return("", store(3, 2));
}

enum RenderDecodeJpegBuffer : int8_t {
    render_decode_jpeg_input,
    render_decode_jpeg_manager,
    render_decode_jpeg_pool
};

struct RenderDecodeJpegCase {
    const char* name{};
    oa::test::Ref bytes{};
    uint32_t length{};
    oa::test::Ref palette{};
    uint8_t input_junk[4]{};
    oa::test::Ref result{};
    /// Index into render_decode_jpeg_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RenderDecodeJpegCalled : uint8_t {
    render_decode_jpeg_calls_allocate,
    render_decode_jpeg_calls_release,
    render_decode_jpeg_calls_environment,
    render_decode_jpeg_calls_diagnostic
};

inline const auto& render_decode_jpeg_cases =
    reference_file.cases<RenderDecodeJpegCase, 1>("render_decode_jpeg");
inline const auto& render_decode_jpeg_calls =
    reference_file.calls<RenderDecodeJpegCalled, 3, 6>("render_decode_jpeg");

struct Diagnostic {
    unsigned count{};
    char message[128]{};

    static void write(void* context, const char* text) noexcept {
        auto& d = *static_cast<Diagnostic*>(context);
        ++d.count;
        std::snprintf(d.message, sizeof(d.message), "%s", text);
    }
};

void check_jpeg() {
    constexpr std::string_view message = "Not a JPEG file: starts with 0x01 0x02";
    const auto& bad = render_decode_jpeg_cases[0];
    Diagnostic d{};
    const auto rejected = oa::formats::jpeg::decode(bad.input_junk, {}, {&d, Diagnostic::write});
    OA_CHECK(rejected.error == oa::formats::jpeg::Error::not_jpeg);
    OA_CHECK(rejected.picture.pixels.empty() && bad.result.offset == 0);
    OA_CHECK(
        render_decode_jpeg_calls[bad.first_call + 3].called == render_decode_jpeg_calls_diagnostic
    );
    OA_CHECK(d.count == 1 && d.message == message);
}
} // namespace

void check_picture_files() {
    check_slots();
    check_writer();
    the_picture_is_stored_as_the_loader_stores_it();
    a_picture_of_another_size_ends_the_program();
    check_jpeg();
}
