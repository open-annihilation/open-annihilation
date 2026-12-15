// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground section dimensions, indexed picture copies and outstanding routines.
#include "oa/kingdoms/present/terrain.hpp"

#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
namespace core = oa::kingdoms::present::core;
namespace terrain = oa::kingdoms::present::terrain;

// Reference cases, generated: set sgrskykjwj, 2 cases. Do not edit by hand.
enum SectionCopyBuffer : int8_t {
    section_copy_source,
    section_copy_target,
    section_copy_samples,
    section_copy_plane
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SectionCopyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SectionCopyCase {
    const char* name{};
    SectionCopyRef surface{};
    int32_t source_width{};
    int32_t source_height{};
    int32_t source_pitch{};
    SectionCopyRef source_pixels{};
    int16_t source_origin_x{};
    int16_t source_origin_y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    SectionCopyRef target_pixels{};
    uint8_t samples_values[8]{};
    SectionCopyRef result{};
    /// Index into section_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into section_copy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SectionCopyCase section_copy_cases[] = {
    {"pitched rows",
     {section_copy_source, 0},
     3,
     2,
     4,
     {section_copy_samples, 0},
     0,
     0,
     256,
     256,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     0,
     6,
     0,
     2},
    {"shifted hotspot",
     {section_copy_source, 0},
     3,
     2,
     4,
     {section_copy_samples, 0},
     1,
     -1,
     256,
     256,
     256,
     {section_copy_plane, 0},
     {10u, 20u, 30u, 250u, 40u, 50u, 60u, 255u},
     {section_copy_target, 0},
     6,
     4,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SectionCopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SectionCopyChange section_copy_changes[] = {
    {section_copy_plane, 0, 0x0a},
    {section_copy_plane, 1, 0x14},
    {section_copy_plane, 2, 0x1e},
    {section_copy_plane, 256, 0x28},
    {section_copy_plane, 257, 0x32},
    {section_copy_plane, 258, 0x3c},
    {section_copy_plane, 256, 0x14},
    {section_copy_plane, 257, 0x1e},
    {section_copy_plane, 512, 0x32},
    {section_copy_plane, 513, 0x3c},
};

enum SectionCopyCalled : uint8_t { section_copy_calls_create, section_copy_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SectionCopyCall {
    SectionCopyCalled called{};
    uint8_t argument_count{};
    SectionCopyRef arguments[3]{};
    SectionCopyRef result{};
};

inline constexpr SectionCopyCall section_copy_calls[] = {
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
    {section_copy_calls_create, 3, {{-3, 0}, {-1, 256}, {-1, 256}}, {section_copy_target, 0}},
    {section_copy_calls_release, 1, {{section_copy_source, 0}}, {-1, 0}},
};
// End of reference cases sgrskykjwj.

/// Checks the shared surface operations for one section, including untouched pixels.
void check_section_copy(const SectionCopyCase& sample) {
    const auto& create = section_copy_calls[sample.first_call];
    OA_CHECK(create.called == section_copy_calls_create);
    OA_CHECK(create.arguments[1].offset == terrain::section_pixels);
    OA_CHECK(create.arguments[2].offset == terrain::section_pixels);

    auto samples = std::to_array(sample.samples_values);
    std::vector<uint8_t> plane(65536, 0xa5);
    auto expected = plane;
    for (const auto& change :
         std::span(section_copy_changes).subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == section_copy_plane);
        expected.at(change.offset) = change.value;
    }

    using Planes = std::array<uint8_t*, 2>;
    Planes planes{samples.data(), plane.data()};
    core::PictureAccess access{};
    access.context = &planes;
    access.resolve = [](void* context, core::PictureReference ref) {
        return static_cast<Planes*>(context)->at(ref - 1);
    };
    access.refer = [](void* context, const void* address) -> core::PictureReference {
        const auto& rows = *static_cast<Planes*>(context);
        OA_CHECK(address == rows[0] || address == rows[1]);
        return address == rows[0] ? 1 : 2;
    };
    core::PictureSurface source{}, target{};
    core::init_surface(
        source,
        sample.source_width,
        sample.source_height,
        sample.source_pitch,
        samples.data(),
        access
    );
    source.origin_x = sample.source_origin_x;
    source.origin_y = sample.source_origin_y;
    core::init_surface(
        target,
        terrain::section_pixels,
        terrain::section_pixels,
        terrain::section_pixels,
        plane.data(),
        access
    );
    OA_CHECK(target.width == sample.target_width);
    OA_CHECK(target.height == sample.target_height);
    OA_CHECK(target.pitch == sample.target_pitch);
    core::render_blit_origin_shifted_rect(access, target, source, 0, 0);
    OA_CHECK(plane == expected);
    OA_CHECK(std::ranges::equal(samples, sample.samples_values));
}

#ifndef _WIN32
/// Checks that calling the unfinished routine names it and aborts.
void check_missing_padding() {
    int ends[2]{};
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto child = fork();
    if (child == 0) {
        close(ends[0]);
        if (dup2(ends[1], STDERR_FILENO) < 0)
            _exit(1);
        close(ends[1]);
        core::ImageBuffers images;
        const auto block = images.allocate(sizeof(core::PictureSurface));
        (void)terrain::render_note_terrain_gap(block, images, {});
        _exit(1);
    }
    close(ends[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char message[128]{};
        const auto length = read(ends[0], message, sizeof message);
        OA_CHECK(length > 0);
        if (length > 0) {
            const std::string_view error(message, static_cast<std::size_t>(length));
            OA_CHECK(error == "not implemented: render_note_terrain_gap\n");
        }
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    close(ends[0]);
}
#endif

} // namespace

int main() {
    constexpr std::string_view expected[] = {
        "render_load_terrain_section",
        "render_note_terrain_gap",
    };
    const auto names = terrain::sections_not_implemented();
    OA_CHECK(std::ranges::equal(names, expected));
    for (const auto name : names)
        std::printf("not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    for (const auto& sample : section_copy_cases)
        check_section_copy(sample);
#ifndef _WIN32
    check_missing_padding();
#endif
    return oa::test::check_exit_status();
}
