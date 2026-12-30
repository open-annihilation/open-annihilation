// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The setup's five steps, drawn at 640 by 480 and at 960 by 540 in a font of
// blocks, in the colours of each game. The SHA-256 of every picture is stored
// here, so a colour that moves to another part shows.

#include "oa/base/sha256.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace first_run = oa::ui::first_run;
namespace kit = oa::ui::kit;
namespace renderer = oa::ui::frontend_renderer;
using first_run::Step;

/// A font whose glyph for byte b is 2 + b % 4 columns by 8 rows, for both roles.
kit::Fonts block_fonts() {
    renderer::TextFont font;
    font.font.nominal_height = 8;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = static_cast<uint16_t>(2 + byte % 4);
        const std::size_t count = std::size_t{width} * 8;
        std::vector<uint8_t> coverage(count, 0);
        for (std::size_t at = 0; at < count; ++at)
            coverage[at] = (at % width + at / width + static_cast<std::size_t>(byte)) % 3 != 0;
        font.font.glyphs[static_cast<std::size_t>(byte)] = oa::formats::fnt::Glyph{
            width, 8, 0, 0, std::vector<uint8_t>(count, 1), std::move(coverage)
        };
    }
    font.ink[1] = static_cast<uint16_t>(renderer::blend_opaque);
    return {font, font, {}, {}};
}

/// Returns a session at a step, with something to draw in each of its parts.
///
/// @param step the step
/// @return the session
first_run::Session session_at(Step step) {
    first_run::Session session;
    auto& model = session.model;
    model.step = step;
    for (const char* name : {"English", "Deutsch", "Esperanto"}) {
        first_run::Card card;
        card.tag = card.own_name = card.english_name = name;
        card.current = model.cards.empty();
        if (model.cards.size() == 2)
            card.kind = first_run::CardKind::pack;
        model.cards.push_back(std::move(card));
    }
    first_run::bind(session);
    for (first_run::GameOffer& offer : model.games) {
        offer.offered = offer.ways = offer.demo_offered = true;
        offer.token = offer.name = &offer == &model.games[0] ? "one" : "two";
        first_run::GameSource source;
        source.title = "setup.exe";
        source.detail = "~/Downloads";
        source.bytes = 970'000'000;
        source.chips.push_back({.name = "Campaign", .bytes = 175'000'000});
        offer.sources.push_back(std::move(source));
        offer.source = 0;
    }
    first_run::choose_how(model.games[0], first_run::How::copy);
    first_run::choose_how(model.games[1], first_run::How::demo);
    model.copy.from = "setup.exe";
    model.copy.overall = "490 MB";
    model.copy.done = 505;
    model.copy.whole = 1000;
    model.copy.running = true;
    for (const auto phase :
         {first_run::CopyPhase::done,
          first_run::CopyPhase::copying,
          first_run::CopyPhase::waiting}) {
        first_run::CopyBundle bundle;
        bundle.name = "Bundle";
        bundle.bytes = 96'000'000;
        bundle.phase = phase;
        bundle.whole = 1000;
        bundle.done = phase == first_run::CopyPhase::waiting ? 0 : 400;
        model.copy.bundles.push_back(std::move(bundle));
    }
    model.library_button = {500, 400, 48, 48};
    model.settings_button = {560, 400, 48, 48};
    model.library_count = 2;
    session.pulse_ms = 400;
    return session;
}

/// Hashes both sizes of a step's picture.
///
/// @param step the step
/// @param fonts the fonts
/// @param tones the colours
/// @param playing the game the Library's picture shows
/// @return the SHA-256 of their red, green and blue, in hexadecimal digits
std::string digest_of(
    Step step, const kit::Fonts& fonts, const kit::Tones& tones, oa::ui::library::GameSlot playing
) {
    first_run::Session session = session_at(step);
    session.model.sample_game = playing;
    oa::base::sha256::Hasher hasher;
    for (const kit::Point size : {kit::Point{640, 480}, kit::Point{960, 540}}) {
        renderer::Surface surface;
        surface.width = static_cast<uint32_t>(size.x);
        surface.height = static_cast<uint32_t>(size.y);
        surface.rgb.assign(std::size_t{surface.width} * surface.height * 3, 0);
        const kit::Frame frame = kit::frame_of({size.x, size.y, 1.0F, 100, {}});
        const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}, &tones};
        first_run::draw(canvas, first_run::lay_out(session, frame, &fonts), session);
        oa::base::sha256::update(hasher, surface.rgb);
    }
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::finish(hasher));
    return {hex.begin(), hex.end()};
}

/// The stored digests of one table of colours, a step each in Step's order.
struct Stored {
    std::string_view name{};                   ///< as a message names it
    const kit::Tones* tones{};                 ///< the colours
    oa::ui::library::GameSlot playing{};       ///< the game the Library's picture shows
    std::array<std::string_view, 5> digests{}; ///< language, game, copying, online, buttons
};

// A mismatch prints the digest the picture has.
constexpr std::array<Stored, 2> kStored{{
    {"olive",
     &kit::olive_tones,
     oa::ui::library::slot_of(oa::platform::GameId::totala, false),
     {"7cfccc81586d2fbe10090ee852f46fc136d4cd180edcfad13ae997c30aa46ac3",
      "2deb32298f43aadf5da4a25eec866c7b24b0493f4604c62939d4a570085f624e",
      "79b53c2c027c5b2afb9e5d285337e71ce57ee639a93075dd7688282bb2841bb8",
      "5d2d00f6f20d50099529454552bc09ce14dc8ca07b9d626ea31bb9255d5d0a5c",
      "6d469c7410ad4f3536d873836c85d29ef77ce6080f0efc0dfa23bb7e0afcdd59"}},
    {"parchment",
     &kit::parchment_tones,
     oa::ui::library::slot_of(oa::platform::GameId::kingdoms, false),
     {"95eff763ebccbe1f379910721c9fc90361b8f2af514cf1db6db9188ed8f50dad",
      "8c5840925e76284872a1f3ba069ed2475193330be14e2064f6b04524137cfdb3",
      "5b15fff8f06c042293769a699e0e26ccd8e0b65f2163ce419c134c8d957310be",
      "f2945dd51c89d607868fba1a15a446bed93648cfa57418725fd40b71de97d424",
      "321c656ab1efbd9a160b7529bfcc2e21318a4932463d95d86a77e4f468fba739"}},
}};

} // namespace

int main() {
    const kit::Fonts fonts = block_fonts();
    for (const Stored& stored : kStored) {
        for (std::size_t at = 0; at < stored.digests.size(); ++at) {
            const std::string digest =
                digest_of(static_cast<Step>(at), fonts, *stored.tones, stored.playing);
            if (digest != stored.digests[at])
                std::fprintf(stderr, "%s step %zu: %s\n", stored.name.data(), at, digest.c_str());
            OA_CHECK(digest == stored.digests[at]);
        }
    }
    return oa::test::check_exit_status();
}
