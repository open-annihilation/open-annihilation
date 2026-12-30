// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of the Game files screen and of the folder chooser, one of each
// role in each state, and the progress dialog, painted in the colours of each
// game. The SHA-256 of every picture is stored here, so a colour that moves
// to another part shows.

#include "oa/app/startup/game_files_paint.hpp"
#include "oa/app/startup/long_work.hpp"
#include "oa/base/sha256.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <cstdio>
#include <string>
#include <string_view>

namespace {

namespace gf = oa::ui::game_files;
namespace kit = oa::ui::kit;
namespace paint = oa::ui::paint;

/// Hashes a canvas's pixels.
///
/// @param canvas the canvas
/// @return the SHA-256, in hexadecimal digits
std::string digest_of(const paint::Canvas& canvas) {
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::digest_of(canvas.rgba));
    return {hex.begin(), hex.end()};
}

/// Paints one part of every role at rest, on, pressed, focused and disabled.
///
/// @param tones the colours
/// @param setup_look the setup's corners, faces and selection
/// @return the picture's hash
std::string parts_digest(const kit::Tones& tones, bool setup_look) {
    constexpr int kRoles = static_cast<int>(kit::all_roles.size());
    constexpr int kStates = 5;
    paint::Canvas canvas = paint::make_canvas(kStates * 60, kRoles * 40);
    kit::DisplayList parts;
    for (int role = 0; role < kRoles; ++role) {
        for (int state = 0; state < kStates; ++state) {
            kit::plain_part(
                parts.items,
                kit::all_roles[static_cast<std::size_t>(role)],
                {state * 60 + 6, role * 40 + 6, 48, 28},
                gf::text_colour
            );
            kit::Item& item = parts.items.back();
            item.glyph = kit::Glyph::folder;
            item.state.on = state == 1;
            item.state.pressed = state == 2;
            item.state.focused = state == 3;
            item.state.disabled = state == 4;
        }
    }
    oa::app::paint_game_files(
        canvas,
        parts,
        nullptr,
        1.0F,
        {},
        tones,
        oa::platform::text_font::Family::interface,
        setup_look
    );
    return digest_of(canvas);
}

/// Paints the progress dialog over a plain window.
///
/// @param tones the colours
/// @param progress how full its bar is; -1 for the spinner
/// @return the picture's hash
std::string progress_digest(const kit::Tones& tones, int32_t progress) {
    paint::Canvas canvas = paint::make_canvas(640, 480);
    const kit::Frame room = kit::frame_of({640, 480, 1.0F, 100, {}});
    oa::app::paint_progress_frame(canvas, room, "Title", "One line", progress, 3, nullptr, tones);
    return digest_of(canvas);
}

/// The stored digests of one table of colours.
struct Stored {
    std::string_view name{};                   ///< as a message names it
    const kit::Tones* tones{};                 ///< the colours
    std::array<std::string_view, 4> digests{}; ///< parts, in the setup's look, bar, spinner
};

// A mismatch prints the digest the picture has.
constexpr std::array<Stored, 2> kStored{{
    {"olive",
     &kit::olive_tones,
     {"d9a80c5f02dd4b4ded5f6921290b2b6477489261354beb59f1aae0c327a95f09",
      "4b3d3a22066048fa46bc66a848833485878804f3e0d2971f31b84c0e2052ec36",
      "3f0cfdbde0e87811ac3bc0265bf849c0733461396b203fa0c3b78552d689f6bb",
      "2c8752a3f1a8f879afa86411c677c5013787d5d9a6666c37679594714be8b76e"}},
    {"parchment",
     &kit::parchment_tones,
     {"0f54bd70b0b680b7797597544850e2f09ff15ad52cab0fa1747b52292b5bc49f",
      "d973daf8603bb8c00b43c4532c7eac02ba555451ad91445ef6b23822f7f552e7",
      "5693f20e48dd633cd0b6fded68cf9a2abb41192989e69c2de5af8a90d0e793fd",
      "e6edf268a3b2faff831880217f3f3c18e2a003445c60356bb3c5c2c1ef0317de"}},
}};

} // namespace

int main() {
    for (const Stored& stored : kStored) {
        const kit::Tones& tones = *stored.tones;
        const std::array<std::string, 4> drawn{
            parts_digest(tones, false),
            parts_digest(tones, true),
            progress_digest(tones, 400),
            progress_digest(tones, -1)
        };
        for (std::size_t at = 0; at < drawn.size(); ++at) {
            if (drawn[at] != stored.digests[at])
                std::fprintf(
                    stderr, "%s picture %zu: %s\n", stored.name.data(), at, drawn[at].c_str()
                );
            OA_CHECK(drawn[at] == stored.digests[at]);
        }
    }
    return oa::test::check_exit_status();
}
