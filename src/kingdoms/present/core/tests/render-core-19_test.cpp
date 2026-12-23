// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture storage, file reads, shared JPEG diagnostics and interface image claims.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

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

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms::present::core;
using oa::kingdoms::present::surface::Frame;

// Reference cases, generated: set tvzxkwmwmp, 5 cases. Do not edit by hand.
enum ClaimSlotBuffer : int8_t { claim_slot_ui, claim_slot_surfaces };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimSlotCase {
    const char* name{};
    ClaimSlotRef owner{};
    uint32_t picture{};
    uint32_t flags{};
    uint32_t palette{};
    ClaimSlotRef ui_surfaces{};
    uint32_t ui_images{};
    int32_t result{};
    /// Index into claim_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClaimSlotCase claim_slot_cases[] = {
    {"missing", {claim_slot_ui, 0}, 0u, 18u, 19u, {claim_slot_surfaces, 0}, 69u, -1, 0, 0},
    {"no surface", {claim_slot_ui, 0}, 33u, 18u, 20u, {claim_slot_surfaces, 0}, 69u, -1, 0, 1},
    {"first surface", {claim_slot_ui, 0}, 1u, 0u, 0u, {claim_slot_surfaces, 0}, 69u, 51, 1, 2},
    {"palette", {claim_slot_ui, 0}, 44u, 2147483666u, 404u, {claim_slot_surfaces, 0}, 69u, 0, 3, 2},
    {"full", {claim_slot_ui, 0}, 83u, 2048u, 20u, {claim_slot_surfaces, 0}, 69u, -1, 5, 2},
};

enum ClaimSlotCalled : uint8_t { claim_slot_calls_store, claim_slot_calls_claim };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClaimSlotCall {
    ClaimSlotCalled called{};
    uint8_t argument_count{};
    ClaimSlotRef arguments[3]{};
    ClaimSlotRef result{};
};

inline constexpr ClaimSlotCall claim_slot_calls[] = {
    {claim_slot_calls_store, 3, {{claim_slot_surfaces, 0}, {-1, 33}, {-1, 20}}, {-1, 4294967295}},
    {claim_slot_calls_store, 3, {{claim_slot_surfaces, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {claim_slot_calls_claim, 3, {{-1, 69}, {-1, 0}, {-1, 2048}}, {-1, 51}},
    {claim_slot_calls_store, 3, {{claim_slot_surfaces, 0}, {-1, 44}, {-1, 404}}, {-1, 389}},
    {claim_slot_calls_claim, 3, {{-1, 69}, {-1, 389}, {-1, 2147485714}}, {-1, 0}},
    {claim_slot_calls_store, 3, {{claim_slot_surfaces, 0}, {-1, 83}, {-1, 20}}, {-1, 32}},
    {claim_slot_calls_claim, 3, {{-1, 69}, {-1, 32}, {-1, 2048}}, {-1, 4294967295}},
};

// End of reference cases tvzxkwmwmp.
// Reference cases, generated: set jmjmnvkqws, 4 cases. Do not edit by hand.
enum LookupSlotBuffer : int8_t { lookup_slot_ui, lookup_slot_surfaces };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LookupSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LookupSlotCase {
    const char* name{};
    LookupSlotRef owner{};
    uint32_t width{};
    uint32_t height{};
    uint32_t pixels{};
    uint32_t flags{};
    LookupSlotRef ui_surfaces{};
    uint32_t ui_images{};
    int32_t result{};
    /// Index into lookup_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LookupSlotCase lookup_slot_cases[] = {
    {"no pixels", {lookup_slot_ui, 0}, 31u, 17u, 0u, 18u, {lookup_slot_surfaces, 0}, 69u, -1, 0, 1},
    {"first surface",
     {lookup_slot_ui, 0},
     66049u,
     65504u,
     13u,
     0u,
     {lookup_slot_surfaces, 0},
     69u,
     1023,
     1,
     2},
    {"pixels",
     {lookup_slot_ui, 0},
     25u,
     16u,
     203u,
     2147483666u,
     {lookup_slot_surfaces, 0},
     69u,
     0,
     3,
     2},
    {"full", {lookup_slot_ui, 0}, 32u, 47u, 808u, 2066u, {lookup_slot_surfaces, 0}, 69u, -1, 5, 2},
};

enum LookupSlotCalled : uint8_t { lookup_slot_calls_store, lookup_slot_calls_claim };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LookupSlotCall {
    LookupSlotCalled called{};
    uint8_t argument_count{};
    LookupSlotRef arguments[4]{};
    LookupSlotRef result{};
};

inline constexpr LookupSlotCall lookup_slot_calls[] = {
    {lookup_slot_calls_store,
     4,
     {{lookup_slot_surfaces, 0}, {-1, 31}, {-1, 17}, {-1, 0}},
     {-1, 4294967295}},
    {lookup_slot_calls_store,
     4,
     {{lookup_slot_surfaces, 0}, {-1, 66049}, {-1, 65504}, {-1, 13}},
     {-1, 0}},
    {lookup_slot_calls_claim, 3, {{-1, 69}, {-1, 0}, {-1, 2048}}, {-1, 1023}},
    {lookup_slot_calls_store,
     4,
     {{lookup_slot_surfaces, 0}, {-1, 25}, {-1, 16}, {-1, 203}},
     {-1, 774}},
    {lookup_slot_calls_claim, 3, {{-1, 69}, {-1, 774}, {-1, 2147485714}}, {-1, 0}},
    {lookup_slot_calls_store,
     4,
     {{lookup_slot_surfaces, 0}, {-1, 32}, {-1, 47}, {-1, 808}},
     {-1, 1}},
    {lookup_slot_calls_claim, 3, {{-1, 69}, {-1, 1}, {-1, 2066}}, {-1, 4294967295}},
};

// End of reference cases jmjmnvkqws.
// Reference cases, generated: set hktzgkmnxz, 4 cases. Do not edit by hand.
enum ReadSlotBuffer : int8_t { read_slot_ui };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadSlotCase {
    const char* name{};
    ReadSlotRef owner{};
    int32_t index{};
    ReadSlotRef ui_surfaces{};
    uint32_t ui_images{};
    uint32_t result{};
    /// Index into read_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadSlotCase read_slot_cases[] = {
    {"index -1", {read_slot_ui, 0}, -1, {-1, 41}, 69u, 0u, 0, 1},
    {"index 0", {read_slot_ui, 0}, 0, {-1, 41}, 69u, 2882400001u, 1, 1},
    {"index 1023", {read_slot_ui, 0}, 1023, {-1, 41}, 69u, 618u, 2, 1},
    {"index 1024", {read_slot_ui, 0}, 1024, {-1, 41}, 69u, 0u, 3, 1},
};

enum ReadSlotCalled : uint8_t { read_slot_calls_read };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadSlotCall {
    ReadSlotCalled called{};
    uint8_t argument_count{};
    ReadSlotRef arguments[2]{};
    ReadSlotRef result{};
};

inline constexpr ReadSlotCall read_slot_calls[] = {
    {read_slot_calls_read, 2, {{-1, 69}, {-1, 4294967295}}, {-1, 0}},
    {read_slot_calls_read, 2, {{-1, 69}, {-1, 0}}, {-1, 2882400001}},
    {read_slot_calls_read, 2, {{-1, 69}, {-1, 1023}}, {-1, 618}},
    {read_slot_calls_read, 2, {{-1, 69}, {-1, 1024}}, {-1, 0}},
};
// End of reference cases hktzgkmnxz.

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

// Reference cases, generated: set nggknxnzss, 3 cases. Do not edit by hand.
enum RenderJpegOpenFileBuffer : int8_t {
    render_jpeg_open_file_filename,
    render_jpeg_open_file_source,
    render_jpeg_open_file_colours,
    render_jpeg_open_file_scratch,
    render_jpeg_open_file_file
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RenderJpegOpenFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RenderJpegOpenFileCase {
    const char* name{};
    RenderJpegOpenFileRef path{};
    RenderJpegOpenFileRef pixels{};
    uint32_t width{};
    uint32_t height{};
    int32_t quality{};
    RenderJpegOpenFileRef palette{};
    uint8_t source_pixels[18]{};
    uint8_t colours_first[6]{};
    uint8_t colours_last[3]{};
    int32_t result{};
    /// Index into render_jpeg_open_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RenderJpegOpenFileCase render_jpeg_open_file_cases[] = {
    {"indexed",
     {render_jpeg_open_file_filename, 0},
     {render_jpeg_open_file_source, 0},
     3u,
     2u,
     83,
     {render_jpeg_open_file_colours, 0},
     {255u, 0u, 1u, 0u, 1u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {33u, 81u, 143u, 188u, 208u, 16u},
     {199u, 8u, 3u},
     1,
     0,
     33},
    {"rgb",
     {render_jpeg_open_file_filename, 0},
     {render_jpeg_open_file_source, 0},
     3u,
     2u,
     1,
     {-1, 0},
     {52u, 111u, 193u, 4u, 86u, 91u, 130u, 177u, 65u, 0u, 128u, 255u, 255u, 0u, 32u, 6u, 72u, 132u},
     {0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u},
     1,
     33,
     31},
    {"bad path",
     {render_jpeg_open_file_filename, 0},
     {render_jpeg_open_file_source, 0},
     3u,
     2u,
     83,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u},
     0,
     64,
     4},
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

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RenderJpegOpenFileCall {
    RenderJpegOpenFileCalled called{};
    uint8_t argument_count{};
    RenderJpegOpenFileRef arguments[4]{};
    RenderJpegOpenFileRef result{};
};

inline constexpr RenderJpegOpenFileCall render_jpeg_open_file_calls[] = {
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 84}}, {render_jpeg_open_file_scratch, 0}},
    {render_jpeg_open_file_calls_environment, 1, {{-3, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_open,
     2,
     {{render_jpeg_open_file_filename, 0}, {-3, 0}},
     {render_jpeg_open_file_file, 0}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 1644}}, {render_jpeg_open_file_scratch, 96}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 18}}, {render_jpeg_open_file_scratch, 1800}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 292}}, {render_jpeg_open_file_scratch, 2100}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 292}}, {render_jpeg_open_file_scratch, 2400}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 292}}, {render_jpeg_open_file_scratch, 2700}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 20108}}, {render_jpeg_open_file_scratch, 3000}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 28}}, {render_jpeg_open_file_scratch, 23120}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 44}}, {render_jpeg_open_file_scratch, 23180}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 44}}, {render_jpeg_open_file_scratch, 23240}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 1292}}, {render_jpeg_open_file_scratch, 24560}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 140}}, {render_jpeg_open_file_scratch, 25900}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 76}}, {render_jpeg_open_file_scratch, 26060}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 76}}, {render_jpeg_open_file_scratch, 26160}},
    {render_jpeg_open_file_calls_write,
     4,
     {{render_jpeg_open_file_scratch, 3012}, {-1, 1}, {-1, 680}, {render_jpeg_open_file_file, 0}},
     {-1, 680}},
    {render_jpeg_open_file_calls_flush, 1, {{render_jpeg_open_file_file, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 26160}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 26060}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 25900}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 24560}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 23240}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 23180}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 23120}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 3000}}, {-1, 0}},
    {render_jpeg_open_file_calls_close, 1, {{render_jpeg_open_file_file, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 96}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 2100}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 2400}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 2700}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 1800}}, {-1, 0}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 84}}, {render_jpeg_open_file_scratch, 0}},
    {render_jpeg_open_file_calls_environment, 1, {{-3, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_open,
     2,
     {{render_jpeg_open_file_filename, 0}, {-3, 0}},
     {render_jpeg_open_file_file, 0}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 1644}}, {render_jpeg_open_file_scratch, 96}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 292}}, {render_jpeg_open_file_scratch, 2100}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 292}}, {render_jpeg_open_file_scratch, 2400}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 292}}, {render_jpeg_open_file_scratch, 2700}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 20108}}, {render_jpeg_open_file_scratch, 3000}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 28}}, {render_jpeg_open_file_scratch, 23120}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 44}}, {render_jpeg_open_file_scratch, 23180}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 44}}, {render_jpeg_open_file_scratch, 23240}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 1292}}, {render_jpeg_open_file_scratch, 24560}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 140}}, {render_jpeg_open_file_scratch, 25900}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 76}}, {render_jpeg_open_file_scratch, 26060}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 76}}, {render_jpeg_open_file_scratch, 26160}},
    {render_jpeg_open_file_calls_write,
     4,
     {{render_jpeg_open_file_scratch, 3012}, {-1, 1}, {-1, 630}, {render_jpeg_open_file_file, 0}},
     {-1, 630}},
    {render_jpeg_open_file_calls_flush, 1, {{render_jpeg_open_file_file, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 26160}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 26060}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 25900}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 24560}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 23240}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 23180}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 23120}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 3000}}, {-1, 0}},
    {render_jpeg_open_file_calls_close, 1, {{render_jpeg_open_file_file, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 96}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 2100}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 2400}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 2700}}, {-1, 0}},
    {render_jpeg_open_file_calls_release, 1, {{render_jpeg_open_file_scratch, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_allocate, 1, {{-1, 84}}, {render_jpeg_open_file_scratch, 0}},
    {render_jpeg_open_file_calls_environment, 1, {{-3, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_open, 2, {{render_jpeg_open_file_filename, 0}, {-3, 0}}, {-1, 0}},
    {render_jpeg_open_file_calls_error,
     3,
     {{-3, 0}, {-3, 0}, {render_jpeg_open_file_filename, 0}},
     {-1, 0}},
};
// End of reference cases nggknxnzss.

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

// Reference cases, generated: set vyqszwmtmm, 2 cases. Do not edit by hand.
enum LoadPictureFileBuffer : int8_t {
    load_picture_file_file,
    load_picture_file_table,
    load_picture_file_bytes,
    load_picture_file_decoded,
    load_picture_file_rgb,
    load_picture_file_samples
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadPictureFileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadPictureFileCase {
    const char* name{};
    LoadPictureFileRef file_ref{};
    uint32_t unused{};
    uint32_t path{};
    LoadPictureFileRef file_table{};
    uint32_t table_clear{};
    int32_t decoded_width{};
    int32_t decoded_height{};
    int32_t decoded_stride{};
    int32_t decoded_components{};
    LoadPictureFileRef decoded_rgb{};
    uint32_t result{};
    /// Index into load_picture_file_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_picture_file_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadPictureFileCase load_picture_file_cases[] = {
    {"four by two",
     {load_picture_file_file, 0},
     0u,
     0u,
     {load_picture_file_table, 0},
     8751632u,
     4,
     2,
     12,
     3,
     {load_picture_file_rgb, 0},
     1u,
     0,
     20,
     0,
     10},
    {"three by one in a wider row",
     {load_picture_file_file, 0},
     0u,
     0u,
     {load_picture_file_table, 0},
     8751632u,
     3,
     2,
     16,
     3,
     {load_picture_file_rgb, 0},
     1u,
     20,
     16,
     10,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadPictureFileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadPictureFileChange load_picture_file_changes[] = {
    {load_picture_file_file, 21, 0x15},    {load_picture_file_file, 23, 0x38},
    {load_picture_file_file, 24, 0x04},    {load_picture_file_file, 28, 0x02},
    {load_picture_file_samples, 0, 0xff},  {load_picture_file_samples, 1, 0xff},
    {load_picture_file_samples, 2, 0x00},  {load_picture_file_samples, 3, 0x80},
    {load_picture_file_samples, 4, 0x21},  {load_picture_file_samples, 5, 0x84},
    {load_picture_file_samples, 6, 0x00},  {load_picture_file_samples, 7, 0xfc},
    {load_picture_file_samples, 8, 0x1f},  {load_picture_file_samples, 9, 0x80},
    {load_picture_file_samples, 10, 0x00}, {load_picture_file_samples, 11, 0x80},
    {load_picture_file_samples, 12, 0x1f}, {load_picture_file_samples, 13, 0xfc},
    {load_picture_file_samples, 14, 0x0f}, {load_picture_file_samples, 15, 0x82},
    {load_picture_file_file, 21, 0x15},    {load_picture_file_file, 23, 0x38},
    {load_picture_file_file, 24, 0x03},    {load_picture_file_file, 28, 0x02},
    {load_picture_file_samples, 0, 0x65},  {load_picture_file_samples, 1, 0x84},
    {load_picture_file_samples, 2, 0x54},  {load_picture_file_samples, 3, 0xc6},
    {load_picture_file_samples, 4, 0xff},  {load_picture_file_samples, 5, 0xff},
    {load_picture_file_samples, 6, 0x18},  {load_picture_file_samples, 7, 0xe3},
    {load_picture_file_samples, 8, 0x18},  {load_picture_file_samples, 9, 0xe3},
    {load_picture_file_samples, 10, 0x19}, {load_picture_file_samples, 11, 0xe3},
};

enum LoadPictureFileCalled : uint8_t {
    load_picture_file_calls_clear,
    load_picture_file_calls_open,
    load_picture_file_calls_size,
    load_picture_file_calls_allocate_bytes,
    load_picture_file_calls_read,
    load_picture_file_calls_close,
    load_picture_file_calls_decode,
    load_picture_file_calls_allocate_samples,
    load_picture_file_calls_free_decoded,
    load_picture_file_calls_free_bytes
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadPictureFileCall {
    LoadPictureFileCalled called{};
    uint8_t argument_count{};
    LoadPictureFileRef arguments[3]{};
    LoadPictureFileRef result{};
};

inline constexpr LoadPictureFileCall load_picture_file_calls[] = {
    {load_picture_file_calls_clear, 1, {{load_picture_file_file, 0}}, {-1, 0}},
    {load_picture_file_calls_open, 1, {{-3, 0}}, {-1, 4096}},
    {load_picture_file_calls_size, 1, {{-1, 4096}}, {-1, 16}},
    {load_picture_file_calls_allocate_bytes, 2, {{-3, 0}, {-1, 16}}, {load_picture_file_bytes, 0}},
    {load_picture_file_calls_read,
     3,
     {{-1, 4096}, {load_picture_file_bytes, 0}, {-1, 16}},
     {-1, 16}},
    {load_picture_file_calls_close, 1, {{-1, 4096}}, {-1, 0}},
    {load_picture_file_calls_decode,
     3,
     {{load_picture_file_bytes, 0}, {-1, 16}, {-1, 0}},
     {load_picture_file_decoded, 0}},
    {load_picture_file_calls_allocate_samples, 1, {{-1, 16}}, {load_picture_file_samples, 0}},
    {load_picture_file_calls_free_decoded, 1, {{load_picture_file_decoded, 0}}, {-1, 0}},
    {load_picture_file_calls_free_bytes, 1, {{load_picture_file_bytes, 0}}, {-1, 0}},
    {load_picture_file_calls_clear, 1, {{load_picture_file_file, 0}}, {-1, 0}},
    {load_picture_file_calls_open, 1, {{-3, 0}}, {-1, 4096}},
    {load_picture_file_calls_size, 1, {{-1, 4096}}, {-1, 16}},
    {load_picture_file_calls_allocate_bytes, 2, {{-3, 0}, {-1, 16}}, {load_picture_file_bytes, 0}},
    {load_picture_file_calls_read,
     3,
     {{-1, 4096}, {load_picture_file_bytes, 0}, {-1, 16}},
     {-1, 16}},
    {load_picture_file_calls_close, 1, {{-1, 4096}}, {-1, 0}},
    {load_picture_file_calls_decode,
     3,
     {{load_picture_file_bytes, 0}, {-1, 16}, {-1, 0}},
     {load_picture_file_decoded, 0}},
    {load_picture_file_calls_allocate_samples, 1, {{-1, 12}}, {load_picture_file_samples, 0}},
    {load_picture_file_calls_free_decoded, 1, {{load_picture_file_decoded, 0}}, {-1, 0}},
    {load_picture_file_calls_free_bytes, 1, {{load_picture_file_bytes, 0}}, {-1, 0}},
};
// End of reference cases vyqszwmtmm.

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

// Each recorded load stores the picture's samples, its width and its height
// on the loader; the same rows stored here give the same samples.
void the_picture_is_stored_as_the_loader_stores_it() {
    for (int case_index = 0; case_index < 2; ++case_index) {
        const LoadPictureFileCase& recorded = load_picture_file_cases[case_index];
        OA_CHECK(recorded.result == 1u);
        OA_CHECK(recorded.decoded_components == 3);
        JPGFile file{};
        uint8_t samples[32];
        std::memset(samples, 0xa5, sizeof samples);
        for (uint32_t i = 0; i < recorded.change_count; ++i) {
            const LoadPictureFileChange& change =
                load_picture_file_changes[recorded.first_change + i];
            if (change.buffer == load_picture_file_file)
                reinterpret_cast<uint8_t*>(&file)[change.offset] = change.value;
            else if (change.buffer == load_picture_file_samples)
                samples[change.offset] = change.value;
        }
        const auto width = file.width();
        const auto height = file.height();
        OA_CHECK(width == recorded.decoded_width);
        OA_CHECK(height == recorded.decoded_height);
        // The loader asks for two bytes a pixel.
        const LoadPictureFileCall& asked = load_picture_file_calls[recorded.first_call + 7];
        OA_CHECK(asked.called == load_picture_file_calls_allocate_samples);
        OA_CHECK(asked.arguments[0].offset == int64_t{width} * height * 2);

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

#ifndef _WIN32
/// Captures the child's diagnostic and whether it aborted.
std::pair<std::string, bool> run_in_child(auto action) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return {};
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        action();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return {};
    }
    std::string written;
    char buffer[256];
    for (;;) {
        const ssize_t got = read(pipe_fds[0], buffer, sizeof buffer);
        if (got <= 0)
            break;
        written.append(buffer, static_cast<std::size_t>(got));
    }
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    return {written, WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT};
}
#endif

// A frame whose size is not the picture's ends the program and names both
// sizes, when only the width is wrong and when only the height is.
void a_picture_of_another_size_ends_the_program() {
#ifndef _WIN32
    const auto missing = run_in_child([] { (void)render_read_image_slot_field({}, 0, {}); });
    OA_CHECK(missing.second);
    OA_CHECK(missing.first == "not implemented: render_image_slot_dword\n");
    const auto store_in_child = [](int32_t width, int32_t height) {
        return run_in_child([&] {
            const std::vector<uint8_t> rgb(3 * 3 * 2, 0x80);
            Frame frame(width, height);
            store_picture(rgb.data(), 3, 2, 9, frame);
        });
    };
    const auto narrow = store_in_child(2, 2);
    OA_CHECK(narrow.second);
    OA_CHECK(narrow.first == "a picture of 3 by 2 cannot be stored in a frame of 2 by 2\n");
    const auto short_frame = store_in_child(3, 3);
    OA_CHECK(short_frame.second);
    OA_CHECK(short_frame.first == "a picture of 3 by 2 cannot be stored in a frame of 3 by 3\n");
    const auto fitting = store_in_child(3, 2);
    OA_CHECK(!fitting.second);
    OA_CHECK(fitting.first.empty());
#endif
}

// Reference cases, generated: set qmrpryygsr, 1 case. Do not edit by hand.
enum RenderDecodeJpegBuffer : int8_t {
    render_decode_jpeg_input,
    render_decode_jpeg_manager,
    render_decode_jpeg_pool
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RenderDecodeJpegRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RenderDecodeJpegCase {
    const char* name{};
    RenderDecodeJpegRef bytes{};
    uint32_t length{};
    RenderDecodeJpegRef palette{};
    uint8_t input_junk[4]{};
    RenderDecodeJpegRef result{};
    /// Index into render_decode_jpeg_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RenderDecodeJpegCase render_decode_jpeg_cases[] = {
    {"not jpeg", {render_decode_jpeg_input, 0}, 4u, {-1, 0}, {1u, 2u, 3u, 4u}, {-1, 0}, 0, 6},
};

enum RenderDecodeJpegCalled : uint8_t {
    render_decode_jpeg_calls_allocate,
    render_decode_jpeg_calls_release,
    render_decode_jpeg_calls_environment,
    render_decode_jpeg_calls_diagnostic
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RenderDecodeJpegCall {
    RenderDecodeJpegCalled called{};
    uint8_t argument_count{};
    RenderDecodeJpegRef arguments[3]{};
    RenderDecodeJpegRef result{};
};

inline constexpr RenderDecodeJpegCall render_decode_jpeg_calls[] = {
    {render_decode_jpeg_calls_allocate, 1, {{-1, 84}}, {render_decode_jpeg_manager, 0}},
    {render_decode_jpeg_calls_environment, 1, {{-3, 0}}, {-1, 0}},
    {render_decode_jpeg_calls_allocate, 1, {{-1, 1788}}, {render_decode_jpeg_pool, 0}},
    {render_decode_jpeg_calls_diagnostic, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {render_decode_jpeg_calls_release, 1, {{render_decode_jpeg_pool, 0}}, {-1, 0}},
    {render_decode_jpeg_calls_release, 1, {{render_decode_jpeg_manager, 0}}, {-1, 0}},
};

// End of reference cases qmrpryygsr.
// Reference cases, generated: set yystkkxkqj, 2 cases. Do not edit by hand.
enum JpgPixelsBuffer : int8_t { jpg_pixels_image };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JpgPixelsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JpgPixelsCase {
    const char* name{};
    JpgPixelsRef self{};
    uint32_t image_pixels{};
    int32_t image_width{};
    int32_t image_height{};
    uint32_t result{};
};

inline constexpr JpgPixelsCase jpg_pixels_cases[] = {
    {"empty", {jpg_pixels_image, 0}, 0u, 0, 0, 0u},
    {"loaded", {jpg_pixels_image, 0}, 5123u, 300, 81, 5123u},
};

// End of reference cases yystkkxkqj.
// Reference cases, generated: set gsgjvgxvzz, 2 cases. Do not edit by hand.
enum JpgWidthBuffer : int8_t { jpg_width_image };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JpgWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JpgWidthCase {
    const char* name{};
    JpgWidthRef self{};
    uint32_t image_pixels{};
    int32_t image_width{};
    int32_t image_height{};
    int32_t result{};
};

inline constexpr JpgWidthCase jpg_width_cases[] = {
    {"empty", {jpg_width_image, 0}, 0u, 0, 0, 0},
    {"loaded", {jpg_width_image, 0}, 5123u, 300, 81, 300},
};

// End of reference cases gsgjvgxvzz.
// Reference cases, generated: set zmtmzjqwxw, 2 cases. Do not edit by hand.
enum JpgHeightBuffer : int8_t { jpg_height_image };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JpgHeightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JpgHeightCase {
    const char* name{};
    JpgHeightRef self{};
    uint32_t image_pixels{};
    int32_t image_width{};
    int32_t image_height{};
    int32_t result{};
};

inline constexpr JpgHeightCase jpg_height_cases[] = {
    {"empty", {jpg_height_image, 0}, 0u, 0, 0, 0},
    {"loaded", {jpg_height_image, 0}, 5123u, 300, 81, 81},
};

// End of reference cases zmtmzjqwxw.
// Reference cases, generated: set wgztvwjhzy, 5 cases. Do not edit by hand.
enum JpgClearBuffer : int8_t { jpg_clear_image, jpg_clear_path, jpg_clear_copy };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JpgClearRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JpgClearCase {
    const char* name{};
    JpgClearRef self{};
    JpgClearRef image_text{};
    uint32_t image_length{};
    uint32_t image_capacity{};
    uint32_t image_pixels{};
    int32_t image_width{};
    int32_t image_height{};
    uint8_t path_owners{};
    uint8_t path_text[3]{};
    JpgClearRef result{};
    /// Index into jpg_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into jpg_clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr JpgClearCase jpg_clear_cases[] = {
    {"empty",
     {jpg_clear_image, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     {0u, 0u, 0u},
     {jpg_clear_image, 0},
     0,
     0,
     0,
     1},
    {"owners 0",
     {jpg_clear_image, 0},
     {jpg_clear_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     0u,
     {97u, 98u, 99u},
     {jpg_clear_image, 0},
     0,
     5,
     1,
     1},
    {"owners 1",
     {jpg_clear_image, 0},
     {jpg_clear_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     1u,
     {97u, 98u, 99u},
     {jpg_clear_image, 0},
     5,
     9,
     2,
     2},
    {"owners 254",
     {jpg_clear_image, 0},
     {jpg_clear_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     254u,
     {97u, 98u, 99u},
     {jpg_clear_image, 0},
     14,
     9,
     4,
     2},
    {"owners 255",
     {jpg_clear_image, 0},
     {jpg_clear_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     255u,
     {97u, 98u, 99u},
     {jpg_clear_image, 0},
     23,
     5,
     6,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct JpgClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr JpgClearChange jpg_clear_changes[] = {
    {jpg_clear_image, 12, 0x00}, {jpg_clear_image, 20, 0x00}, {jpg_clear_image, 24, 0x00},
    {jpg_clear_image, 28, 0x00}, {jpg_clear_path, 1, 0x00},   {jpg_clear_image, 9, 0x12},
    {jpg_clear_image, 12, 0x00}, {jpg_clear_image, 16, 0x1f}, {jpg_clear_image, 20, 0x00},
    {jpg_clear_image, 24, 0x00}, {jpg_clear_image, 28, 0x00}, {jpg_clear_path, 0, 0x00},
    {jpg_clear_copy, 2, 0x62},   {jpg_clear_copy, 3, 0x63},   {jpg_clear_image, 9, 0x12},
    {jpg_clear_image, 12, 0x00}, {jpg_clear_image, 16, 0x1f}, {jpg_clear_image, 20, 0x00},
    {jpg_clear_image, 24, 0x00}, {jpg_clear_image, 28, 0x00}, {jpg_clear_path, 0, 0xfd},
    {jpg_clear_copy, 2, 0x62},   {jpg_clear_copy, 3, 0x63},   {jpg_clear_image, 12, 0x00},
    {jpg_clear_image, 20, 0x00}, {jpg_clear_image, 24, 0x00}, {jpg_clear_image, 28, 0x00},
    {jpg_clear_path, 1, 0x00},
};

enum JpgClearCalled : uint8_t { jpg_clear_calls_release, jpg_clear_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct JpgClearCall {
    JpgClearCalled called{};
    uint8_t argument_count{};
    JpgClearRef arguments[1]{};
    JpgClearRef result{};
};

inline constexpr JpgClearCall jpg_clear_calls[] = {
    {jpg_clear_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {jpg_clear_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_clear_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_clear_calls_allocate, 1, {{-1, 33}}, {jpg_clear_copy, 0}},
    {jpg_clear_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_clear_calls_allocate, 1, {{-1, 33}}, {jpg_clear_copy, 0}},
    {jpg_clear_calls_release, 1, {{-1, 123}}, {-1, 0}},
};

// End of reference cases wgztvwjhzy.
// Reference cases, generated: set myvprxgjkt, 5 cases. Do not edit by hand.
enum JpgDestroyBuffer : int8_t { jpg_destroy_image, jpg_destroy_path, jpg_destroy_copy };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JpgDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JpgDestroyCase {
    const char* name{};
    JpgDestroyRef self{};
    JpgDestroyRef image_text{};
    uint32_t image_length{};
    uint32_t image_capacity{};
    uint32_t image_pixels{};
    int32_t image_width{};
    int32_t image_height{};
    uint8_t path_owners{};
    uint8_t path_text[3]{};
    /// Index into jpg_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into jpg_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr JpgDestroyCase jpg_destroy_cases[] = {
    {"empty", {jpg_destroy_image, 0}, {-1, 0}, 0u, 0u, 0u, 0, 0, 0u, {0u, 0u, 0u}, 0, 3, 0, 1},
    {"owners 0",
     {jpg_destroy_image, 0},
     {jpg_destroy_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     0u,
     {97u, 98u, 99u},
     3,
     12,
     1,
     2},
    {"owners 1",
     {jpg_destroy_image, 0},
     {jpg_destroy_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     1u,
     {97u, 98u, 99u},
     15,
     14,
     3,
     3},
    {"owners 254",
     {jpg_destroy_image, 0},
     {jpg_destroy_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     254u,
     {97u, 98u, 99u},
     29,
     14,
     6,
     3},
    {"owners 255",
     {jpg_destroy_image, 0},
     {jpg_destroy_path, 1},
     3u,
     10u,
     123u,
     42,
     85,
     255u,
     {97u, 98u, 99u},
     43,
     12,
     9,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct JpgDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr JpgDestroyChange jpg_destroy_changes[] = {
    {jpg_destroy_image, 0, 0x10},  {jpg_destroy_image, 1, 0x26},  {jpg_destroy_image, 2, 0xd5},
    {jpg_destroy_image, 0, 0x10},  {jpg_destroy_image, 1, 0x26},  {jpg_destroy_image, 2, 0xd5},
    {jpg_destroy_image, 8, 0x00},  {jpg_destroy_image, 9, 0x00},  {jpg_destroy_image, 11, 0x00},
    {jpg_destroy_image, 12, 0x00}, {jpg_destroy_image, 16, 0x00}, {jpg_destroy_image, 20, 0x00},
    {jpg_destroy_image, 24, 0x00}, {jpg_destroy_image, 28, 0x00}, {jpg_destroy_path, 1, 0x00},
    {jpg_destroy_image, 0, 0x10},  {jpg_destroy_image, 1, 0x26},  {jpg_destroy_image, 2, 0xd5},
    {jpg_destroy_image, 8, 0x00},  {jpg_destroy_image, 9, 0x00},  {jpg_destroy_image, 11, 0x00},
    {jpg_destroy_image, 12, 0x00}, {jpg_destroy_image, 16, 0x00}, {jpg_destroy_image, 20, 0x00},
    {jpg_destroy_image, 24, 0x00}, {jpg_destroy_image, 28, 0x00}, {jpg_destroy_path, 0, 0x00},
    {jpg_destroy_copy, 2, 0x62},   {jpg_destroy_copy, 3, 0x63},   {jpg_destroy_image, 0, 0x10},
    {jpg_destroy_image, 1, 0x26},  {jpg_destroy_image, 2, 0xd5},  {jpg_destroy_image, 8, 0x00},
    {jpg_destroy_image, 9, 0x00},  {jpg_destroy_image, 11, 0x00}, {jpg_destroy_image, 12, 0x00},
    {jpg_destroy_image, 16, 0x00}, {jpg_destroy_image, 20, 0x00}, {jpg_destroy_image, 24, 0x00},
    {jpg_destroy_image, 28, 0x00}, {jpg_destroy_path, 0, 0xfd},   {jpg_destroy_copy, 2, 0x62},
    {jpg_destroy_copy, 3, 0x63},   {jpg_destroy_image, 0, 0x10},  {jpg_destroy_image, 1, 0x26},
    {jpg_destroy_image, 2, 0xd5},  {jpg_destroy_image, 8, 0x00},  {jpg_destroy_image, 9, 0x00},
    {jpg_destroy_image, 11, 0x00}, {jpg_destroy_image, 12, 0x00}, {jpg_destroy_image, 16, 0x00},
    {jpg_destroy_image, 20, 0x00}, {jpg_destroy_image, 24, 0x00}, {jpg_destroy_image, 28, 0x00},
    {jpg_destroy_path, 1, 0x00},
};

enum JpgDestroyCalled : uint8_t { jpg_destroy_calls_release, jpg_destroy_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct JpgDestroyCall {
    JpgDestroyCalled called{};
    uint8_t argument_count{};
    JpgDestroyRef arguments[1]{};
    JpgDestroyRef result{};
};

inline constexpr JpgDestroyCall jpg_destroy_calls[] = {
    {jpg_destroy_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {jpg_destroy_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_destroy_calls_release, 1, {{jpg_destroy_path, 0}}, {-1, 0}},
    {jpg_destroy_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_destroy_calls_allocate, 1, {{-1, 33}}, {jpg_destroy_copy, 0}},
    {jpg_destroy_calls_release, 1, {{jpg_destroy_copy, 0}}, {-1, 0}},
    {jpg_destroy_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_destroy_calls_allocate, 1, {{-1, 33}}, {jpg_destroy_copy, 0}},
    {jpg_destroy_calls_release, 1, {{jpg_destroy_copy, 0}}, {-1, 0}},
    {jpg_destroy_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {jpg_destroy_calls_release, 1, {{jpg_destroy_path, 0}}, {-1, 0}},
};

// End of reference cases myvprxgjkt.
// Reference cases, generated: set vktgjmnnzj, 5 cases. Do not edit by hand.
enum JpgLoadBuffer : int8_t {
    jpg_load_image,
    jpg_load_operations,
    jpg_load_path,
    jpg_load_input,
    jpg_load_scratch,
    jpg_load_out
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JpgLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JpgLoadCase {
    const char* name{};
    JpgLoadRef self{};
    uint32_t lead{};
    JpgLoadRef filename{};
    uint32_t length_arg{};
    uint32_t capacity{};
    JpgLoadRef image_table{};
    uint32_t image_pixels{};
    uint32_t image_width{};
    uint32_t image_height{};
    uint8_t path_shares{};
    uint32_t result{};
    /// Index into jpg_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into jpg_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr JpgLoadCase jpg_load_cases[] = {
    {"picture",
     {jpg_load_image, 0},
     0u,
     {jpg_load_path, 1},
     5u,
     10u,
     {jpg_load_operations, 0},
     43u,
     8u,
     6u,
     2u,
     1u,
     0,
     19,
     0,
     31},
    {"empty",
     {jpg_load_image, 0},
     0u,
     {jpg_load_path, 1},
     5u,
     10u,
     {jpg_load_operations, 0},
     43u,
     8u,
     6u,
     2u,
     0u,
     19,
     4,
     31,
     4},
    {"short",
     {jpg_load_image, 0},
     0u,
     {jpg_load_path, 1},
     5u,
     10u,
     {jpg_load_operations, 0},
     43u,
     8u,
     6u,
     2u,
     0u,
     23,
     4,
     35,
     7},
    {"missing",
     {jpg_load_image, 0},
     0u,
     {jpg_load_path, 1},
     5u,
     10u,
     {jpg_load_operations, 0},
     43u,
     8u,
     6u,
     2u,
     0u,
     27,
     4,
     42,
     2},
    {"junk",
     {jpg_load_image, 0},
     0u,
     {jpg_load_path, 1},
     5u,
     10u,
     {jpg_load_operations, 0},
     43u,
     8u,
     6u,
     2u,
     0u,
     31,
     4,
     44,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct JpgLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr JpgLoadChange jpg_load_changes[] = {
    {jpg_load_image, 20, 0x00}, {jpg_load_image, 21, 0x97}, {jpg_load_image, 22, 0x07},
    {jpg_load_image, 23, 0x38}, {jpg_load_image, 24, 0x03}, {jpg_load_image, 28, 0x02},
    {jpg_load_path, 0, 0x01},   {jpg_load_out, 0, 0x05},    {jpg_load_out, 1, 0xa9},
    {jpg_load_out, 2, 0x05},    {jpg_load_out, 3, 0xa9},    {jpg_load_out, 4, 0x87},
    {jpg_load_out, 5, 0xfe},    {jpg_load_out, 6, 0x06},    {jpg_load_out, 7, 0xa9},
    {jpg_load_out, 8, 0xb3},    {jpg_load_out, 9, 0xde},    {jpg_load_out, 10, 0xc0},
    {jpg_load_out, 11, 0xc4},   {jpg_load_image, 20, 0x00}, {jpg_load_image, 24, 0x00},
    {jpg_load_image, 28, 0x00}, {jpg_load_path, 0, 0x01},   {jpg_load_image, 20, 0x00},
    {jpg_load_image, 24, 0x00}, {jpg_load_image, 28, 0x00}, {jpg_load_path, 0, 0x01},
    {jpg_load_image, 20, 0x00}, {jpg_load_image, 24, 0x00}, {jpg_load_image, 28, 0x00},
    {jpg_load_path, 0, 0x01},   {jpg_load_image, 20, 0x00}, {jpg_load_image, 24, 0x00},
    {jpg_load_image, 28, 0x00}, {jpg_load_path, 0, 0x01},
};

enum JpgLoadCalled : uint8_t {
    jpg_load_calls_open,
    jpg_load_calls_close,
    jpg_load_calls_length,
    jpg_load_calls_read,
    jpg_load_calls_input_bytes,
    jpg_load_calls_release_input,
    jpg_load_calls_allocate,
    jpg_load_calls_release,
    jpg_load_calls_environment,
    jpg_load_calls_pixels,
    jpg_load_calls_free,
    jpg_load_calls_diagnostic
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct JpgLoadCall {
    JpgLoadCalled called{};
    uint8_t argument_count{};
    JpgLoadRef arguments[3]{};
    JpgLoadRef result{};
};

inline constexpr JpgLoadCall jpg_load_calls[] = {
    {jpg_load_calls_free, 1, {{-1, 43}}, {-1, 0}},
    {jpg_load_calls_open, 1, {{jpg_load_path, 1}}, {-1, 517}},
    {jpg_load_calls_length, 1, {{-1, 517}}, {-1, 680}},
    {jpg_load_calls_input_bytes, 2, {{-3, 0}, {-1, 680}}, {jpg_load_input, 0}},
    {jpg_load_calls_read, 3, {{-1, 517}, {jpg_load_input, 0}, {-1, 680}}, {-1, 680}},
    {jpg_load_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {jpg_load_calls_allocate, 1, {{-1, 84}}, {jpg_load_scratch, 0}},
    {jpg_load_calls_environment, 1, {{-3, 0}}, {-1, 0}},
    {jpg_load_calls_allocate, 1, {{-1, 1788}}, {jpg_load_scratch, 32768}},
    {jpg_load_calls_allocate, 1, {{-1, 16268}}, {jpg_load_scratch, 65536}},
    {jpg_load_calls_allocate, 1, {{-1, 28}}, {jpg_load_scratch, 98304}},
    {jpg_load_calls_allocate, 1, {{-1, 1292}}, {jpg_load_scratch, 131072}},
    {jpg_load_calls_allocate, 1, {{-1, 140}}, {jpg_load_scratch, 163840}},
    {jpg_load_calls_allocate, 1, {{-1, 76}}, {jpg_load_scratch, 196608}},
    {jpg_load_calls_allocate, 1, {{-1, 76}}, {jpg_load_scratch, 229376}},
    {jpg_load_calls_allocate, 1, {{-1, 28}}, {jpg_load_scratch, 262144}},
    {jpg_load_calls_allocate, 1, {{-1, 20}}, {jpg_load_scratch, 294912}},
    {jpg_load_calls_allocate, 1, {{-1, 18}}, {jpg_load_scratch, 327680}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 262144}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 229376}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 196608}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 163840}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 131072}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 98304}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 65536}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 32768}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 0}}, {-1, 0}},
    {jpg_load_calls_pixels, 1, {{-1, 12}}, {jpg_load_out, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 327680}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 294912}}, {-1, 0}},
    {jpg_load_calls_release_input, 1, {{jpg_load_input, 0}}, {-1, 0}},
    {jpg_load_calls_free, 1, {{-1, 43}}, {-1, 0}},
    {jpg_load_calls_open, 1, {{jpg_load_path, 1}}, {-1, 517}},
    {jpg_load_calls_length, 1, {{-1, 517}}, {-1, 0}},
    {jpg_load_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {jpg_load_calls_free, 1, {{-1, 43}}, {-1, 0}},
    {jpg_load_calls_open, 1, {{jpg_load_path, 1}}, {-1, 517}},
    {jpg_load_calls_length, 1, {{-1, 517}}, {-1, 680}},
    {jpg_load_calls_input_bytes, 2, {{-3, 0}, {-1, 680}}, {jpg_load_input, 0}},
    {jpg_load_calls_read, 3, {{-1, 517}, {jpg_load_input, 0}, {-1, 680}}, {-1, 10}},
    {jpg_load_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {jpg_load_calls_release_input, 1, {{jpg_load_input, 0}}, {-1, 0}},
    {jpg_load_calls_free, 1, {{-1, 43}}, {-1, 0}},
    {jpg_load_calls_open, 1, {{jpg_load_path, 1}}, {-1, 0}},
    {jpg_load_calls_free, 1, {{-1, 43}}, {-1, 0}},
    {jpg_load_calls_open, 1, {{jpg_load_path, 1}}, {-1, 517}},
    {jpg_load_calls_length, 1, {{-1, 517}}, {-1, 4}},
    {jpg_load_calls_input_bytes, 2, {{-3, 0}, {-1, 4}}, {jpg_load_input, 0}},
    {jpg_load_calls_read, 3, {{-1, 517}, {jpg_load_input, 0}, {-1, 4}}, {-1, 4}},
    {jpg_load_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {jpg_load_calls_allocate, 1, {{-1, 84}}, {jpg_load_scratch, 0}},
    {jpg_load_calls_environment, 1, {{-3, 0}}, {-1, 0}},
    {jpg_load_calls_allocate, 1, {{-1, 1788}}, {jpg_load_scratch, 32768}},
    {jpg_load_calls_diagnostic, 3, {{-3, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 32768}}, {-1, 0}},
    {jpg_load_calls_release, 1, {{jpg_load_scratch, 0}}, {-1, 0}},
    {jpg_load_calls_release_input, 1, {{jpg_load_input, 0}}, {-1, 0}},
};

// End of reference cases vktgjmnnzj.
// Reference cases, generated: set jsqqmsxypv, 3 cases. Do not edit by hand.
enum PngPackBuffer : int8_t { png_pack_image, png_pack_rows, png_pack_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PngPackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PngPackCase {
    const char* name{};
    PngPackRef self{};
    PngPackRef image_indices{};
    PngPackRef image_samples{};
    uint8_t image_first[8]{};
    uint8_t image_last[4]{};
    uint32_t image_width{};
    uint32_t image_height{};
    uint8_t rows_pixels[6]{};
    PngPackRef result{};
    /// Index into png_pack_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into png_pack_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PngPackCase png_pack_cases[] = {
    {"empty",
     {png_pack_image, 0},
     {-1, 0},
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u},
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"cached",
     {png_pack_image, 0},
     {png_pack_rows, 0},
     {png_pack_out, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u},
     3u,
     2u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     {png_pack_out, 0},
     0,
     0,
     0,
     0},
    {"two rows",
     {png_pack_image, 0},
     {png_pack_rows, 0},
     {-1, 0},
     {255u, 7u, 8u, 122u, 8u, 248u, 255u, 12u},
     {7u, 128u, 129u, 1u},
     3u,
     2u,
     {255u, 0u, 1u, 1u, 0u, 255u},
     {png_pack_out, 0},
     0,
     14,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PngPackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PngPackChange png_pack_changes[] = {
    {png_pack_image, 25, 0x16},
    {png_pack_image, 27, 0x38},
    {png_pack_out, 0, 0x10},
    {png_pack_out, 1, 0x02},
    {png_pack_out, 2, 0x01},
    {png_pack_out, 3, 0x7c},
    {png_pack_out, 4, 0xff},
    {png_pack_out, 5, 0x07},
    {png_pack_out, 6, 0xff},
    {png_pack_out, 7, 0x07},
    {png_pack_out, 8, 0x01},
    {png_pack_out, 9, 0x7c},
    {png_pack_out, 10, 0x10},
    {png_pack_out, 11, 0x02},
};

enum PngPackCalled : uint8_t { png_pack_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PngPackCall {
    PngPackCalled called{};
    uint8_t argument_count{};
    PngPackRef arguments[1]{};
    PngPackRef result{};
};

inline constexpr PngPackCall png_pack_calls[] = {
    {png_pack_calls_allocate, 1, {{-1, 24}}, {png_pack_out, 0}},
};

// End of reference cases jsqqmsxypv.
// Reference cases, generated: set ttmskwgzpw, 7 cases. Do not edit by hand.
enum ReadPngBuffer : int8_t {
    read_png_image,
    read_png_path,
    read_png_reader,
    read_png_header,
    read_png_end_info,
    read_png_palette,
    read_png_rows,
    read_png_flat,
    read_png_packed
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadPngRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadPngCase {
    const char* name{};
    ReadPngRef self{};
    uint32_t lead{};
    ReadPngRef filename{};
    uint32_t length{};
    uint32_t capacity{};
    uint8_t image_last_colour[4]{};
    uint32_t image_indices{};
    uint32_t image_samples{};
    uint32_t image_width{};
    uint32_t image_height{};
    uint8_t path_shares{};
    uint8_t path_text[5]{};
    uint32_t header_width{};
    uint32_t header_height{};
    uint32_t header_flags{};
    uint32_t header_stride{};
    ReadPngRef header_palette{};
    uint16_t header_entries{};
    uint8_t header_depth{};
    uint8_t header_colour{};
    uint8_t palette_first[6]{};
    uint8_t palette_last[3]{};
    uint8_t result{};
    /// Index into read_png_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_png_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadPngCase read_png_cases[] = {
    {"rgb",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     0u,
     9u,
     {read_png_palette, 0},
     0u,
     8u,
     2u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     1u,
     0,
     33,
     0,
     18},
    {"indexed",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     253u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     8u,
     3u,
     {read_png_palette, 0},
     256u,
     8u,
     3u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     1u,
     33,
     25,
     18,
     16},
    {"short palette",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     8u,
     3u,
     {read_png_palette, 0},
     255u,
     8u,
     3u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     1u,
     58,
     15,
     34,
     16},
    {"grey",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     0u,
     9u,
     {read_png_palette, 0},
     0u,
     8u,
     0u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     0u,
     73,
     10,
     50,
     10},
    {"deep",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     0u,
     9u,
     {read_png_palette, 0},
     0u,
     16u,
     2u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     0u,
     83,
     10,
     60,
     10},
    {"missing",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     0u,
     9u,
     {read_png_palette, 0},
     0u,
     8u,
     2u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     0u,
     93,
     10,
     70,
     3},
    {"bad signature",
     {read_png_image, 0},
     0u,
     {read_png_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     3u,
     2u,
     0u,
     9u,
     {read_png_palette, 0},
     0u,
     8u,
     2u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     0u,
     103,
     10,
     73,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadPngChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadPngChange read_png_changes[] = {
    {read_png_image, 8, 0x01},    {read_png_image, 9, 0x15},    {read_png_image, 11, 0x38},
    {read_png_image, 12, 0x05},   {read_png_image, 16, 0x0e},   {read_png_image, 20, 0x00},
    {read_png_image, 21, 0x00},   {read_png_image, 24, 0x00},   {read_png_image, 25, 0x27},
    {read_png_image, 27, 0x38},   {read_png_image, 1052, 0x03}, {read_png_image, 1056, 0x02},
    {read_png_flat, 0, 0xff},     {read_png_flat, 1, 0xff},     {read_png_flat, 2, 0xff},
    {read_png_flat, 3, 0x07},     {read_png_flat, 4, 0x07},     {read_png_flat, 5, 0x07},
    {read_png_flat, 6, 0x08},     {read_png_flat, 7, 0x08},     {read_png_flat, 8, 0x08},
    {read_png_flat, 9, 0xf8},     {read_png_flat, 14, 0xf8},    {read_png_flat, 15, 0xff},
    {read_png_flat, 17, 0x80},    {read_png_packed, 0, 0xff},   {read_png_packed, 1, 0x7f},
    {read_png_packed, 4, 0x21},   {read_png_packed, 5, 0x04},   {read_png_packed, 7, 0x7c},
    {read_png_packed, 8, 0x1f},   {read_png_packed, 10, 0x10},  {read_png_packed, 11, 0x7c},
    {read_png_image, 8, 0x01},    {read_png_image, 9, 0x15},    {read_png_image, 11, 0x38},
    {read_png_image, 12, 0x05},   {read_png_image, 16, 0x0e},   {read_png_image, 20, 0x00},
    {read_png_image, 21, 0x26},   {read_png_image, 23, 0x38},   {read_png_image, 24, 0x00},
    {read_png_image, 28, 0xff},   {read_png_image, 29, 0xf8},   {read_png_image, 30, 0x07},
    {read_png_image, 32, 0x01},   {read_png_image, 33, 0x02},   {read_png_image, 34, 0x03},
    {read_png_image, 1048, 0x08}, {read_png_image, 1049, 0x81}, {read_png_image, 1050, 0xff},
    {read_png_image, 1051, 0x00}, {read_png_image, 1052, 0x03}, {read_png_image, 1056, 0x02},
    {read_png_flat, 1, 0x01},     {read_png_flat, 2, 0xff},     {read_png_flat, 3, 0x01},
    {read_png_flat, 5, 0xff},     {read_png_image, 8, 0x01},    {read_png_image, 9, 0x15},
    {read_png_image, 11, 0x38},   {read_png_image, 12, 0x05},   {read_png_image, 16, 0x0e},
    {read_png_image, 20, 0x00},   {read_png_image, 21, 0x26},   {read_png_image, 23, 0x38},
    {read_png_image, 24, 0x00},   {read_png_image, 1052, 0x03}, {read_png_image, 1056, 0x02},
    {read_png_flat, 1, 0x01},     {read_png_flat, 2, 0xff},     {read_png_flat, 3, 0x01},
    {read_png_flat, 5, 0xff},     {read_png_image, 8, 0x01},    {read_png_image, 9, 0x15},
    {read_png_image, 11, 0x38},   {read_png_image, 12, 0x05},   {read_png_image, 16, 0x0e},
    {read_png_image, 20, 0x00},   {read_png_image, 21, 0x00},   {read_png_image, 24, 0x00},
    {read_png_image, 1052, 0x03}, {read_png_image, 1056, 0x02}, {read_png_image, 8, 0x01},
    {read_png_image, 9, 0x15},    {read_png_image, 11, 0x38},   {read_png_image, 12, 0x05},
    {read_png_image, 16, 0x0e},   {read_png_image, 20, 0x00},   {read_png_image, 21, 0x00},
    {read_png_image, 24, 0x00},   {read_png_image, 1052, 0x03}, {read_png_image, 1056, 0x02},
    {read_png_image, 8, 0x01},    {read_png_image, 9, 0x15},    {read_png_image, 11, 0x38},
    {read_png_image, 12, 0x05},   {read_png_image, 16, 0x0e},   {read_png_image, 20, 0x00},
    {read_png_image, 21, 0x00},   {read_png_image, 24, 0x00},   {read_png_image, 1052, 0x00},
    {read_png_image, 1056, 0x00}, {read_png_image, 8, 0x01},    {read_png_image, 9, 0x15},
    {read_png_image, 11, 0x38},   {read_png_image, 12, 0x05},   {read_png_image, 16, 0x0e},
    {read_png_image, 20, 0x00},   {read_png_image, 21, 0x00},   {read_png_image, 24, 0x00},
    {read_png_image, 1052, 0x00}, {read_png_image, 1056, 0x00},
};

enum ReadPngCalled : uint8_t {
    read_png_calls_open,
    read_png_calls_close,
    read_png_calls_read,
    read_png_calls_create,
    read_png_calls_info,
    read_png_calls_read_info,
    read_png_calls_update_info,
    read_png_calls_read_rows,
    read_png_calls_finish,
    read_png_calls_discard,
    read_png_calls_allocate,
    read_png_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadPngCall {
    ReadPngCalled called{};
    uint8_t argument_count{};
    ReadPngRef arguments[4]{};
    ReadPngRef result{};
};

inline constexpr ReadPngCall read_png_calls[] = {
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 517}},
    {read_png_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {read_png_calls_create, 4, {{-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {read_png_reader, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_header, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_end_info, 0}},
    {read_png_calls_read_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_update_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 26}}, {read_png_rows, 0}},
    {read_png_calls_read_rows, 2, {{read_png_reader, 0}, {read_png_rows, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 18}}, {read_png_flat, 0}},
    {read_png_calls_release, 1, {{read_png_rows, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 12}}, {read_png_packed, 0}},
    {read_png_calls_release, 1, {{read_png_flat, 0}}, {-1, 0}},
    {read_png_calls_finish, 2, {{read_png_reader, 0}, {read_png_end_info, 0}}, {-1, 0}},
    {read_png_calls_discard, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_png_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 517}},
    {read_png_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {read_png_calls_create, 4, {{-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {read_png_reader, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_header, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_end_info, 0}},
    {read_png_calls_read_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_update_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 14}}, {read_png_rows, 0}},
    {read_png_calls_read_rows, 2, {{read_png_reader, 0}, {read_png_rows, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 6}}, {read_png_flat, 0}},
    {read_png_calls_release, 1, {{read_png_rows, 0}}, {-1, 0}},
    {read_png_calls_finish, 2, {{read_png_reader, 0}, {read_png_end_info, 0}}, {-1, 0}},
    {read_png_calls_discard, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_png_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 517}},
    {read_png_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {read_png_calls_create, 4, {{-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {read_png_reader, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_header, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_end_info, 0}},
    {read_png_calls_read_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_update_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 14}}, {read_png_rows, 0}},
    {read_png_calls_read_rows, 2, {{read_png_reader, 0}, {read_png_rows, 0}}, {-1, 0}},
    {read_png_calls_allocate, 1, {{-1, 6}}, {read_png_flat, 0}},
    {read_png_calls_release, 1, {{read_png_rows, 0}}, {-1, 0}},
    {read_png_calls_finish, 2, {{read_png_reader, 0}, {read_png_end_info, 0}}, {-1, 0}},
    {read_png_calls_discard, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_png_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 517}},
    {read_png_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {read_png_calls_create, 4, {{-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {read_png_reader, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_header, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_end_info, 0}},
    {read_png_calls_read_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_discard, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_png_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 517}},
    {read_png_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {read_png_calls_create, 4, {{-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {read_png_reader, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_header, 0}},
    {read_png_calls_info, 1, {{read_png_reader, 0}}, {read_png_end_info, 0}},
    {read_png_calls_read_info, 2, {{read_png_reader, 0}, {read_png_header, 0}}, {-1, 0}},
    {read_png_calls_discard, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {read_png_calls_close, 1, {{-1, 517}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {read_png_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {read_png_calls_open, 1, {{read_png_path, 1}}, {-1, 517}},
    {read_png_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {read_png_calls_close, 1, {{-1, 517}}, {-1, 0}},
};

// End of reference cases ttmskwgzpw.
// Reference cases, generated: set xjnvyyqxzt, 4 cases. Do not edit by hand.
enum PngNameBuffer : int8_t { png_name_image, png_name_old, png_name_path, png_name_copy };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PngNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PngNameCase {
    const char* name{};
    PngNameRef self{};
    uint32_t lead{};
    PngNameRef filename{};
    uint32_t length{};
    uint32_t capacity{};
    PngNameRef image_text{};
    uint32_t image_length{};
    uint32_t image_capacity{};
    uint8_t old_owners{};
    uint8_t path_owners{};
    uint8_t path_name[5]{};
    uint8_t result{};
    /// Index into png_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into png_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PngNameCase png_name_cases[] = {
    {"share 0",
     {png_name_image, 0},
     0u,
     {png_name_path, 1},
     5u,
     14u,
     {png_name_old, 1},
     3u,
     31u,
     1u,
     0u,
     {122u, 46u, 112u, 110u, 103u},
     0u,
     0,
     4,
     0,
     1},
    {"share 253",
     {png_name_image, 0},
     0u,
     {png_name_path, 1},
     5u,
     14u,
     {png_name_old, 1},
     3u,
     31u,
     1u,
     253u,
     {122u, 46u, 112u, 110u, 103u},
     0u,
     4,
     4,
     1,
     1},
    {"share 254",
     {png_name_image, 0},
     0u,
     {png_name_path, 1},
     5u,
     14u,
     {png_name_old, 1},
     3u,
     31u,
     1u,
     254u,
     {122u, 46u, 112u, 110u, 103u},
     0u,
     8,
     9,
     2,
     2},
    {"share 255",
     {png_name_image, 0},
     0u,
     {png_name_path, 1},
     5u,
     14u,
     {png_name_old, 1},
     3u,
     31u,
     1u,
     255u,
     {122u, 46u, 112u, 110u, 103u},
     0u,
     17,
     8,
     4,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PngNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PngNameChange png_name_changes[] = {
    {png_name_image, 9, 0x16},  {png_name_image, 12, 0x05}, {png_name_image, 16, 0x0e},
    {png_name_old, 0, 0x00},    {png_name_image, 9, 0x16},  {png_name_image, 12, 0x05},
    {png_name_image, 16, 0x0e}, {png_name_old, 0, 0x00},    {png_name_image, 9, 0x17},
    {png_name_image, 12, 0x05}, {png_name_old, 0, 0x00},    {png_name_path, 0, 0xfd},
    {png_name_copy, 1, 0x7a},   {png_name_copy, 2, 0x2e},   {png_name_copy, 3, 0x70},
    {png_name_copy, 4, 0x6e},   {png_name_copy, 5, 0x67},   {png_name_image, 9, 0x17},
    {png_name_image, 12, 0x05}, {png_name_old, 0, 0x00},    {png_name_copy, 1, 0x7a},
    {png_name_copy, 2, 0x2e},   {png_name_copy, 3, 0x70},   {png_name_copy, 4, 0x6e},
    {png_name_copy, 5, 0x67},
};

enum PngNameCalled : uint8_t {
    png_name_calls_open,
    png_name_calls_allocate,
    png_name_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PngNameCall {
    PngNameCalled called{};
    uint8_t argument_count{};
    PngNameRef arguments[1]{};
    PngNameRef result{};
};

inline constexpr PngNameCall png_name_calls[] = {
    {png_name_calls_open, 1, {{png_name_path, 1}}, {-1, 0}},
    {png_name_calls_open, 1, {{png_name_path, 1}}, {-1, 0}},
    {png_name_calls_allocate, 1, {{-1, 33}}, {png_name_copy, 0}},
    {png_name_calls_open, 1, {{png_name_copy, 1}}, {-1, 0}},
    {png_name_calls_allocate, 1, {{-1, 33}}, {png_name_copy, 0}},
    {png_name_calls_open, 1, {{png_name_copy, 1}}, {-1, 0}},
    {png_name_calls_release, 1, {{png_name_path, 0}}, {-1, 0}},
};
// End of reference cases xjnvyyqxzt.

// Reference cases, generated: set vpgvjsttvm, 1 case. Do not edit by hand.
enum PngRowErrorBuffer : int8_t {
    png_row_error_image,
    png_row_error_path,
    png_row_error_reader,
    png_row_error_header,
    png_row_error_end_info,
    png_row_error_palette,
    png_row_error_rows,
    png_row_error_flat,
    png_row_error_packed
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PngRowErrorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PngRowErrorCase {
    const char* name{};
    PngRowErrorRef self{};
    uint32_t lead{};
    PngRowErrorRef filename{};
    uint32_t length{};
    uint32_t capacity{};
    uint8_t image_last_colour[4]{};
    uint32_t image_indices{};
    uint32_t image_samples{};
    uint32_t image_width{};
    uint32_t image_height{};
    uint8_t path_shares{};
    uint8_t path_text[5]{};
    uint32_t reader_initialized{};
    uint32_t reader_rows{};
    uint32_t header_width{};
    uint32_t header_height{};
    uint32_t header_flags{};
    uint32_t header_stride{};
    PngRowErrorRef header_palette{};
    uint16_t header_entries{};
    uint8_t header_depth{};
    uint8_t header_colour{};
    uint8_t palette_first[6]{};
    uint8_t palette_last[3]{};
    uint8_t result{};
    /// Index into png_row_error_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into png_row_error_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PngRowErrorCase png_row_error_cases[] = {
    {"row failure",
     {png_row_error_image, 0},
     0u,
     {png_row_error_path, 1},
     5u,
     14u,
     {123u, 254u, 212u, 193u},
     321u,
     123u,
     73u,
     82u,
     1u,
     {120u, 46u, 112u, 110u, 103u},
     64u,
     2u,
     3u,
     2u,
     0u,
     9u,
     {png_row_error_palette, 0},
     0u,
     8u,
     2u,
     {255u, 248u, 7u, 1u, 2u, 3u},
     {8u, 129u, 255u},
     0u,
     0,
     11,
     0,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PngRowErrorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PngRowErrorChange png_row_error_changes[] = {
    {png_row_error_image, 8, 0x01},
    {png_row_error_image, 9, 0x15},
    {png_row_error_image, 11, 0x38},
    {png_row_error_image, 12, 0x05},
    {png_row_error_image, 16, 0x0e},
    {png_row_error_image, 20, 0x00},
    {png_row_error_image, 21, 0x25},
    {png_row_error_image, 23, 0x38},
    {png_row_error_image, 24, 0x00},
    {png_row_error_image, 1052, 0x03},
    {png_row_error_image, 1056, 0x02},
};

enum PngRowErrorCalled : uint8_t {
    png_row_error_calls_open,
    png_row_error_calls_close,
    png_row_error_calls_read,
    png_row_error_calls_create,
    png_row_error_calls_info,
    png_row_error_calls_read_info,
    png_row_error_calls_update_info,
    png_row_error_calls_finish,
    png_row_error_calls_discard,
    png_row_error_calls_allocate,
    png_row_error_calls_release,
    png_row_error_calls_error,
    png_row_error_calls_log
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PngRowErrorCall {
    PngRowErrorCalled called{};
    uint8_t argument_count{};
    PngRowErrorRef arguments[4]{};
    PngRowErrorRef result{};
};

inline constexpr PngRowErrorCall png_row_error_calls[] = {
    {png_row_error_calls_release, 1, {{-1, 321}}, {-1, 0}},
    {png_row_error_calls_release, 1, {{-1, 123}}, {-1, 0}},
    {png_row_error_calls_open, 1, {{png_row_error_path, 1}}, {-1, 517}},
    {png_row_error_calls_read, 3, {{-1, 517}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {png_row_error_calls_create,
     4,
     {{-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {png_row_error_reader, 0}},
    {png_row_error_calls_info, 1, {{png_row_error_reader, 0}}, {png_row_error_header, 0}},
    {png_row_error_calls_info, 1, {{png_row_error_reader, 0}}, {png_row_error_end_info, 0}},
    {png_row_error_calls_read_info,
     2,
     {{png_row_error_reader, 0}, {png_row_error_header, 0}},
     {-1, 0}},
    {png_row_error_calls_update_info,
     2,
     {{png_row_error_reader, 0}, {png_row_error_header, 0}},
     {-1, 0}},
    {png_row_error_calls_allocate, 1, {{-1, 26}}, {png_row_error_rows, 0}},
    {png_row_error_calls_error, 2, {{png_row_error_reader, 0}, {-3, 0}}, {-1, 0}},
    {png_row_error_calls_log, 3, {{-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {png_row_error_calls_discard, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {png_row_error_calls_close, 1, {{-1, 517}}, {-1, 0}},
};
// End of reference cases vpgvjsttvm.

/// Applies only the recorded changes to the named buffer.
template <class Case, class Changes, class Buffer>
void apply(const Case& c, const Changes& changes, int buffer, Buffer& target) {
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(target));
            if (change.offset < sizeof(target))
                reinterpret_cast<uint8_t*>(&target)[change.offset] = change.value;
        }
    }
}

void check_accessors() {
    for (const auto& c : jpg_pixels_cases)
        OA_CHECK((JPGFile{{}, c.image_pixels, c.image_width, c.image_height}.pixels() == c.result));
    for (const auto& c : jpg_width_cases)
        OA_CHECK((JPGFile{{}, c.image_pixels, c.image_width, c.image_height}.width() == c.result));
    for (const auto& c : jpg_height_cases)
        OA_CHECK((JPGFile{{}, c.image_pixels, c.image_width, c.image_height}.height() == c.result));
}

template <class Case, class Changes, class Calls>
void check_emptying(const Case& c, const Changes& changes, const Calls& calls, bool destroy) {
    ImageBuffers memory;
    JPGFile jpg{};
    auto& file = jpg.file;
    const auto path = memory.name({reinterpret_cast<const char*>(c.path_text), c.image_length});
    const auto old = path.characters;
    if (old) {
        memory.bytes(old)[0] = c.path_owners;
        file.text = old;
        file.cleared_after_text = static_cast<int32_t>(c.image_length);
        file.cleared_tail = static_cast<int32_t>(c.image_capacity);
    }
    jpg.samples = c.image_pixels ? memory.allocate(2) : 0;
    const auto pixels = jpg.samples;
    jpg.columns = c.image_width;
    jpg.rows = c.image_height;
    auto expected = jpg;
    apply(c, changes, 0, expected);
    uint8_t name[12]{c.path_owners};
    std::copy_n(c.path_text, 3, name + 1);
    apply(c, changes, 1, name);
    uint8_t copy[33]{};
    apply(c, changes, 2, copy);
    if (destroy) {
        jpg.destroy(memory, 18, 42);
        OA_CHECK(file.calls == 42);
        expected.file.calls = 42;
    } else {
        OA_CHECK(jpg.clear(memory) == &jpg);
    }
    const bool copied = c.call_count == (destroy ? 3u : 2u);
    if (copied) {
        OA_CHECK(calls[c.first_call + 1].arguments[0].offset == 33);
        OA_CHECK(std::memcmp(memory.bytes(old).data(), name, sizeof(name)) == 0);
        if (!destroy) {
            OA_CHECK(file.text && file.text != old);
            expected.file.text = file.text;
            if (file.text) {
                const auto block = memory.bytes(file.text);
                OA_CHECK(block.size() == 33);
                OA_CHECK(block.size() == 33 && std::memcmp(block.data(), copy, sizeof(copy)) == 0);
            }
        }
    } else if (old) {
        if (destroy)
            OA_CHECK(memory.bytes(old).empty());
        else
            OA_CHECK(std::memcmp(memory.bytes(old).data(), name, sizeof(name)) == 0);
    }
    if (pixels && (destroy || !copied))
        OA_CHECK(memory.bytes(pixels).empty());
    OA_CHECK(std::memcmp(&expected, &jpg, sizeof(jpg)) == 0);
}

struct Diagnostic {
    unsigned count{};
    char message[128]{};

    static void write(void* context, const char* text) noexcept {
        auto& d = *static_cast<Diagnostic*>(context);
        ++d.count;
        std::snprintf(d.message, sizeof(d.message), "%s", text);
    }
};

unsigned count_calls(const auto& c, const auto& calls, auto operation) {
    const auto events = std::span(calls).subspan(c.first_call, c.call_count);
    return static_cast<unsigned>(
        std::count_if(events.begin(), events.end(), [operation](const auto& event) {
            return event.called == operation;
        })
    );
}

void check_jpeg(const std::filesystem::path& root) {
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
    const auto filename = (root / "x.jpg").string();
    for (const auto& c : jpg_load_cases) {
        const std::string_view name = c.name;
        if (name == "picture") {
            const auto& input = render_jpeg_open_file_cases[0];
            uint8_t palette[768]{};
            std::copy_n(input.colours_first, 6, palette);
            std::copy_n(input.colours_last, 3, palette + 765);
            OA_CHECK(
                render_jpeg_open_file(
                    filename.c_str(),
                    std::span(input.source_pixels).first<6>(),
                    input.width,
                    input.height,
                    input.quality,
                    palette
                ) == 1
            );
        } else if (name != "missing") {
            std::ofstream out(filename, std::ios::binary);
            if (name == "junk")
                out.write(reinterpret_cast<const char*>(bad.input_junk), bad.length);
            if (name == "short")
                out.write("short read", 10);
        }
        oa::AssetStore assets(root);
        ImageBuffers buffers;
        JPGFile jpg{
            {},
            buffers.allocate(1),
            static_cast<int32_t>(c.image_width),
            static_cast<int32_t>(c.image_height)
        };
        auto expected = jpg;
        expected.samples = c.image_pixels;
        apply(c, jpg_load_changes, jpg_load_image, expected);
        auto path = buffers.name("x.jpg");
        path.capacity = c.capacity;
        buffers.bytes(path.characters)[0] = c.path_shares;
        uint8_t shares = c.path_shares;
        apply(c, jpg_load_changes, jpg_load_path, shares);
        Diagnostic diagnostic{};
        const auto result = jpg.load(buffers, assets, path, {&diagnostic, Diagnostic::write});
        OA_CHECK(result == static_cast<int32_t>(c.result));
        OA_CHECK(jpg.width() == expected.width() && jpg.height() == expected.height());
        OA_CHECK((jpg.pixels() != 0) == (expected.pixels() != 0));
        OA_CHECK(buffers.bytes(path.characters)[0] == shares);
        OA_CHECK(jpg.file.text == 0);
        if (result) {
            uint8_t packed[12]{};
            apply(c, jpg_load_changes, jpg_load_out, packed);
            const auto got = buffers.bytes(jpg.pixels());
            OA_CHECK(got.size() == 12 && std::memcmp(got.data(), packed, 12) == 0);
        }
        // A short file on disk contains fewer bytes than a complete image.
        // Only a short read from a longer file fails before the decoder sees it.
        if (name != "short")
            OA_CHECK(diagnostic.count == count_calls(c, jpg_load_calls, jpg_load_calls_diagnostic));
        if (name == "junk") {
            OA_CHECK(diagnostic.message == message);
            OA_CHECK(jpg.load(buffers, assets, path) == 0);
        }
        if (name != "missing")
            OA_CHECK(std::remove(filename.c_str()) == 0);
    }
}

void check_indexed() {
    for (const auto& c : png_pack_cases) {
        ImageBuffers buffers;
        pngfile png{};
        png.width = c.image_width;
        png.height = c.image_height;
        std::memcpy(static_cast<void*>(png.palette), c.image_first, 8);
        std::memcpy(static_cast<void*>(&png.palette[255]), c.image_last, 4);
        if (c.image_indices.buffer == png_pack_rows) {
            png.image.owned_first = buffers.allocate(6);
            std::copy_n(c.rows_pixels, 6, buffers.bytes(png.image.owned_first).begin());
        }
        if (c.image_samples.buffer == png_pack_out) {
            png.image.owned_second = buffers.allocate(24);
            std::memset(buffers.bytes(png.image.owned_second).data(), 0xa5, 24);
        }
        const auto cached = png.image.owned_second;
        const auto pixels = png.pack_rgb565(buffers);
        OA_CHECK((pixels != 0) == (c.result.buffer == png_pack_out));
        OA_CHECK(png.pack_rgb565(buffers) == pixels);
        if (!pixels)
            continue;
        if (cached)
            OA_CHECK(pixels == cached);
        const auto got = buffers.bytes(pixels);
        if (c.call_count)
            OA_CHECK(
                got.size() ==
                static_cast<std::size_t>(png_pack_calls[c.first_call].arguments[0].offset)
            );
        uint8_t expected[24];
        std::memset(expected, 0xa5, 24);
        apply(c, png_pack_changes, png_pack_out, expected);
        OA_CHECK(got.size() == 24 && std::memcmp(got.data(), expected, 12) == 0);
        if (got.size() == 24)
            OA_CHECK(std::all_of(got.begin() + 12, got.end(), [cached](uint8_t b) {
                return b == (cached ? 0xa5 : 0);
            }));
    }
}

void check_names(const std::filesystem::path& root) {
    oa::AssetStore assets(root);
    for (const auto& c : png_name_cases) {
        ImageBuffers buffers;
        pngfile image{};
        auto& file = image.image.file;
        auto old = buffers.name("old");
        buffers.bytes(old.characters)[0] = c.old_owners;
        file.text = old.characters;
        file.cleared_after_text = static_cast<int32_t>(c.image_length);
        file.cleared_tail = static_cast<int32_t>(c.image_capacity);
        auto expected = file;
        apply(c, png_name_changes, png_name_image, expected);
        auto path = buffers.name({reinterpret_cast<const char*>(c.path_name), c.length});
        path.capacity = c.capacity;
        buffers.bytes(path.characters)[0] = c.path_owners;
        OA_CHECK(image.read_image(buffers, assets, path) == c.result);
        const auto calls = std::span(png_name_calls).subspan(c.first_call, c.call_count);
        bool released = false;
        for (const auto& call : calls) {
            switch (call.called) {
            case png_name_calls_open:
                OA_CHECK(
                    (file.text == path.characters) == (call.arguments[0].buffer == png_name_path)
                );
                break;
            case png_name_calls_allocate: {
                uint8_t copy[33]{};
                apply(c, png_name_changes, png_name_copy, copy);
                const auto block = buffers.bytes(file.text);
                OA_CHECK(static_cast<int64_t>(block.size()) == call.arguments[0].offset);
                OA_CHECK(
                    block.size() == sizeof(copy) &&
                    std::memcmp(block.data(), copy, sizeof(copy)) == 0
                );
                break;
            }
            case png_name_calls_release:
                OA_CHECK(buffers.bytes(path.characters).empty());
                released = true;
                break;
            }
        }
        if (!released) {
            auto after = c.path_owners;
            apply(c, png_name_changes, png_name_path, after);
            OA_CHECK(buffers.bytes(path.characters)[0] == after);
        }
        auto before = c.old_owners;
        apply(c, png_name_changes, png_name_old, before);
        OA_CHECK(buffers.bytes(old.characters)[0] == before);
        expected.text = file.text;
        OA_CHECK(std::memcmp(&file, &expected, sizeof(file)) == 0);
    }
}

void check_png(const std::filesystem::path& root) {
    namespace png = oa::formats::png;
    const auto check = [&](const auto& c,
                           const auto& changes,
                           auto target,
                           auto flat_target,
                           unsigned row_errors,
                           unsigned finishes) {
        const bool bad_row = row_errors != 0;
        const std::string_view label = c.name;
        std::vector<uint8_t> bytes;
        if (label != "missing" && label != "bad signature") {
            png::Header header{
                c.header_width,
                c.header_height,
                c.header_depth,
                static_cast<png::ColorType>(c.header_colour)
            };
            std::vector<png::Rgb> palette(c.header_entries);
            if (!palette.empty()) {
                std::memcpy(static_cast<void*>(palette.data()), c.palette_first, 6);
                if (palette.size() == 256)
                    std::memcpy(static_cast<void*>(&palette.back()), c.palette_last, 3);
            }
            std::vector<uint8_t> rows(png::row_bytes(header, {}) * header.height);
            uint8_t flat[18]{};
            if (!bad_row)
                apply(c, changes, flat_target, flat);
            if (c.result)
                std::copy_n(flat, rows.size(), rows.begin());
            OA_CHECK(png::write({header, palette, rows}, &bytes));
            if (bad_row) {
                // Keep the header and the IDAT length and type, but omit its data.
                bytes.resize(41);
            }
        } else {
            bytes.assign(8, 42);
        }
        const auto filename = root / "x.png";
        if (label != "missing") {
            std::ofstream out(filename, std::ios::binary);
            out.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
        }
        oa::AssetStore assets(root);
        ImageBuffers buffers;
        auto path = buffers.name("x.png");
        path.capacity = c.capacity;
        buffers.bytes(path.characters)[0] = c.path_shares;
        pngfile image{};
        std::memcpy(static_cast<void*>(&image.palette[255]), c.image_last_colour, 4);
        image.width = c.image_width;
        image.height = c.image_height;
        image.image.owned_first = buffers.allocate(1);
        image.image.owned_second = buffers.allocate(1);
        auto expected = image;
        expected.image.owned_first = c.image_indices;
        expected.image.owned_second = c.image_samples;
        apply(c, changes, target, expected);
        unsigned errors = 0;
        png::Messages messages{&errors, nullptr, [](void* user, const char*) {
                                   ++*static_cast<unsigned*>(user);
                               }};
        const auto result = image.read_image(buffers, assets, path, messages);
        OA_CHECK(result == c.result);
        OA_CHECK(result == finishes);
        OA_CHECK(errors == row_errors);
        OA_CHECK(image.image.file.text == path.characters);
        OA_CHECK(buffers.bytes(path.characters)[0] == c.path_shares);
        OA_CHECK((image.image.owned_first != 0) == (expected.image.owned_first != 0));
        OA_CHECK((image.image.owned_second != 0) == (expected.image.owned_second != 0));
        expected.image.file.text = path.characters;
        expected.image.owned_first = image.image.owned_first;
        expected.image.owned_second = image.image.owned_second;
        OA_CHECK(std::memcmp(&image, &expected, sizeof(image)) == 0);
        if (!bad_row && image.image.owned_first) {
            uint8_t indices[6]{};
            apply(c, changes, flat_target, indices);
            const auto got = buffers.bytes(image.image.owned_first);
            OA_CHECK(got.size() == 6 && std::memcmp(got.data(), indices, 6) == 0);
        }
        if (image.image.owned_second) {
            uint8_t packed[12]{};
            apply(c, changes, read_png_packed, packed);
            const auto got = buffers.bytes(image.image.owned_second);
            OA_CHECK(got.size() == 12 && std::memcmp(got.data(), packed, 12) == 0);
        }
        if (label != "missing")
            OA_CHECK(std::filesystem::remove(filename));
    };
    for (const auto& c : read_png_cases)
        check(
            c,
            read_png_changes,
            read_png_image,
            read_png_flat,
            0,
            count_calls(c, read_png_calls, read_png_calls_finish)
        );
    for (const auto& c : png_row_error_cases)
        check(
            c,
            png_row_error_changes,
            png_row_error_image,
            png_row_error_rows,
            count_calls(c, png_row_error_calls, png_row_error_calls_error),
            0
        );
}

void reject_oversized_png(const std::filesystem::path& root) {
    // A 32768 by 32768 header would require a 4 GiB cache. Refuse it before allocating.
    constexpr uint8_t bytes[]{0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00,
                              0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00,
                              0x80, 0x00, 0x08, 0x02, 0x00, 0x00, 0x00, 0x4b, 0x1e, 0x34, 0x28,
                              0x00, 0x00, 0x00, 0x09, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63,
                              0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x5e, 0xff, 0x7d, 0xf9, 0x00,
                              0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
    const auto filename = root / "large.png";
    {
        std::ofstream out(filename, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    }
    oa::AssetStore assets(root);
    ImageBuffers buffers;
    pngfile image{};
    OA_CHECK(image.read_image(buffers, assets, buffers.name("large.png")) == 0);
    OA_CHECK(image.width == 32768 && image.height == 32768);
    OA_CHECK(!image.image.owned_first && !image.image.owned_second);
    OA_CHECK(std::filesystem::remove(filename));
}
} // namespace

void check_render_core_19() {
    OA_CHECK(pending_render_core_19().empty());
    check_slots();
    check_writer();
    the_picture_is_stored_as_the_loader_stores_it();
    a_picture_of_another_size_ends_the_program();
    check_accessors();
    for (const auto& c : jpg_clear_cases)
        check_emptying(c, jpg_clear_changes, jpg_clear_calls, false);
    for (const auto& c : jpg_destroy_cases)
        check_emptying(c, jpg_destroy_changes, jpg_destroy_calls, true);
    check_indexed();
    const auto root = std::filesystem::temp_directory_path() /
                      ("oa-pictures-" + std::to_string(std::random_device{}()));
    OA_CHECK(std::filesystem::create_directory(root));
    check_jpeg(root);
    check_names(root);
    check_png(root);
    reject_oversized_png(root);
    OA_CHECK(std::filesystem::remove(root));
}
