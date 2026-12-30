// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The drawing tests of this module in one program. A call of a drawing
// service nobody supplied ends the program, and the shared picture decoder
// can be called from here.

#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include "oa/formats/jpeg.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

#include <span>
#include <string_view>
#include <type_traits>

void check_sprites();
void check_picture_copies();
void check_renderer_resources();
void check_packed_models();
void check_picture_points();
void check_gif_playback();
void check_interface_drawing();
void check_image_slots();
void check_texture_size();
void check_software_textures();
void check_software_backend();
void check_software_drawing();
void check_cursor_pixels();
void check_picture_files();
void check_scaled_pictures();
void check_picture_animation();

namespace {

void check_shared_picture_call() {
    namespace jpeg = oa::formats::jpeg;
    static_assert(std::is_same_v<
                  decltype(jpeg::decode),
                  jpeg::Decoded(
                      std::span<const uint8_t>, std::span<const uint8_t>, jpeg::DiagnosticHooks
                  )>);
    const jpeg::Decoded picture = jpeg::decode({});
    OA_CHECK(picture.error == jpeg::Error::empty);
}

/// A bound service comes back untouched; an unset one reaches the stop with its name.
void check_require_hook() {
    using oa::kingdoms::present::core::require_hook;
    using Service = int (*)(int);
    std::string_view stopped;
    int stops = 0;
    const auto stop = [&](std::string_view name) {
        stopped = name;
        ++stops;
    };
    const Service twice = [](int value) { return value * 2; };
    const Service bound = require_hook(twice, "bound service", stop);
    OA_CHECK(bound == twice);
    OA_CHECK(bound(21) == 42);
    OA_CHECK(stops == 0);
    const Service unset = require_hook(Service{}, "unset service", stop);
    OA_CHECK(unset == nullptr);
    OA_CHECK(stops == 1);
    OA_CHECK(stopped == "unset service");
}

void check_not_implemented_ends_the_program() {
    oa::test::expect_abort_with("not implemented: render_closest_palette_index", [] {
        oa::kingdoms::present::core::not_implemented("render_closest_palette_index");
    });
}

} // namespace

int main() {
    check_sprites();
    check_picture_copies();
    check_renderer_resources();
    check_packed_models();
    check_picture_points();
    check_gif_playback();
    check_interface_drawing();
    check_image_slots();
    check_texture_size();
    check_software_textures();
    check_software_backend();
    check_software_drawing();
    check_cursor_pixels();
    check_picture_files();
    check_scaled_pictures();
    check_picture_animation();
    check_shared_picture_call();
    check_require_hook();
    check_not_implemented_ends_the_program();
    return oa::test::check_exit_status();
}
