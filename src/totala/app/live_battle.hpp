// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture behind the shell's table (oa/app/shell/live_picture.hpp),
// for a game whose battle Runtime does not run.
#pragma once

#include "renderer_effects.hpp"

#include "oa/app/shell/live_picture.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace oa::app {

/// What the machine and the command line ask of the pictures.
struct LiveMachine {
    bool fail_check{};        ///< have the device's self-check fail
    bool light{};             ///< a light machine, whose pictures lay no sun shadow
    uint32_t draw_threads{1}; ///< threads a picture is made on, this one among them
};

/// Owns the picture a table draws. It outlives every use of the table.
class LiveBattle {
  public:

    /// Makes one that has drawn nothing and holds no device.
    ///
    /// @param machine what the machine and the command line ask
    explicit LiveBattle(const LiveMachine& machine);
    LiveBattle(const LiveBattle&) = delete;
    LiveBattle& operator=(const LiveBattle&) = delete;

    /// Lets go of the pictures and the device.
    ~LiveBattle();

    /// Returns the table a game draws through.
    ///
    /// @return the table, whose context is this object
    [[nodiscard]] LivePictureHooks hooks() noexcept;

  private:

    struct Parts;
    std::unique_ptr<Parts> parts_;
};

/// The card's lights for one picture. Wreck glow stays off: Kingdoms has no
/// burning wreck. The clock is the simulation's seconds, thirty ticks to one.
struct PictureLights {
    renderer_effects::Settings settings{};
    double simulation_seconds{};
};

/// @param weapon coloured weapon lighting, in percent; zero draws none
/// @param heat heat distortion, in percent; zero draws none
/// @param tick the simulation's tick
/// @return the switches and the clock the card's lights pass takes
[[nodiscard]] inline PictureLights
picture_lights(uint32_t weapon, uint32_t heat, uint32_t tick) noexcept {
    PictureLights asked;
    asked.settings.coloured_lighting = weapon != 0;
    asked.settings.wreck_glow = false;
    asked.settings.heat_sizzle = heat != 0;
    asked.simulation_seconds = static_cast<double>(tick) / 30.0;
    return asked;
}

/// How bright an effect's picture has to be, from 0 to 1, to give off light or
/// heat. Smoke, blood and the shadow of a shot are darker.
inline constexpr float glowing_brightness = 0.3F;

/// How bright a colour looks.
///
/// @param colour each channel from 0 to 1
/// @return from 0 for black to 1 for white
[[nodiscard]] constexpr float brightness_of(const std::array<float, 3>& colour) noexcept {
    return 0.299F * colour[0] + 0.587F * colour[1] + 0.114F * colour[2];
}

/// The colour of a picture whose file holds colours, as effect_picture_colour
/// takes it of one that holds palette indices. A large picture is sampled.
///
/// @param art the picture
/// @param widen the game's colours for a texel of 5 bits a channel, or null
/// @return its colour; nothing when nothing of it is covered or all is black
[[nodiscard]] inline std::optional<std::array<float, 3>> packed_picture_colour(
    const oa::present::scene::PackedPicture& art,
    std::array<uint8_t, 3> (*widen)(uint16_t sample) noexcept
) noexcept {
    using oa::present::scene::PackedFormat;
    if (art.pixels == nullptr || art.width <= 0 || art.height <= 0)
        return std::nullopt;
    const auto count = static_cast<std::size_t>(art.width) * static_cast<std::size_t>(art.height);
    std::array<double, 3> sums{};
    double weight = 0;
    constexpr std::size_t samples = 1024;
    for (std::size_t i = 0; i < count; i += 1 + count / samples) {
        const uint16_t texel = art.pixels[i];
        std::array<uint8_t, 3> colour{};
        double covered = 1;
        if (art.format == PackedFormat::argb4444) {
            covered = (texel >> 12) / 15.0;
            for (int channel = 0; channel < 3; ++channel)
                colour[channel] = static_cast<uint8_t>((texel >> (8 - 4 * channel) & 15) * 17);
        } else {
            if (texel == 0)
                continue;
            if (widen != nullptr) {
                colour = widen(texel);
            } else {
                for (int channel = 0; channel < 3; ++channel) {
                    const int five = texel >> (10 - 5 * channel) & 31;
                    colour[channel] = static_cast<uint8_t>(five << 3 | five >> 2);
                }
            }
        }
        const double bright = covered * (colour[0] + colour[1] + colour[2]);
        for (int channel = 0; channel < 3; ++channel)
            sums[channel] += colour[channel] * bright;
        weight += bright;
    }
    if (weight <= 0)
        return std::nullopt;
    return std::array<float, 3>{
        static_cast<float>(sums[0] / weight / 255.0),
        static_cast<float>(sums[1] / weight / 255.0),
        static_cast<float>(sums[2] / weight / 255.0),
    };
}

/// The colour of an effect picture, each channel from 0 to 1: the mean of its
/// covered texels, weighted by each texel's brightness. A light table's
/// indices are not colours, and neither is a picture with nothing covered or
/// only black.
///
/// @param sprite the effect the game drew
/// @param profile the game's colours for that picture
/// @return its colour; nothing when the picture names none
[[nodiscard]] inline std::optional<std::array<float, 3>> effect_picture_colour(
    const oa::present::scene::SpriteDraw& sprite, const oa::present::GameRenderProfile* profile
) noexcept {
    if (sprite.packed != nullptr)
        return packed_picture_colour(
            *sprite.packed, profile != nullptr ? profile->widen_sample : nullptr
        );
    const auto* art = sprite.frame;
    if (art == nullptr || art->width == 0 || art->height == 0 || profile == nullptr ||
        profile->colours == nullptr)
        return std::nullopt;
    const auto count = static_cast<std::size_t>(art->width) * static_cast<std::size_t>(art->height);
    if (art->pixels.size() < count)
        return std::nullopt;
    const auto tables = profile->colours(profile->context, sprite.use, sprite.colour_set);
    double red = 0;
    double green = 0;
    double blue = 0;
    double weight = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const bool on = art->coverage.empty() ? art->pixels[i] != art->transparency_index
                                              : i < art->coverage.size() && art->coverage[i] != 0;
        if (!on)
            continue;
        const auto at = static_cast<std::size_t>(art->pixels[i]) * oa::palette_entry_bytes;
        if (at + 2 >= tables.palette.size())
            continue;
        const double channel_red = tables.palette[at];
        const double channel_green = tables.palette[at + 1];
        const double channel_blue = tables.palette[at + 2];
        const double bright = channel_red + channel_green + channel_blue;
        if (bright <= 0)
            continue;
        red += channel_red * bright;
        green += channel_green * bright;
        blue += channel_blue * bright;
        weight += bright;
    }
    if (weight <= 0)
        return std::nullopt;
    return std::array<float, 3>{
        static_cast<float>(red / weight / 255.0),
        static_cast<float>(green / weight / 255.0),
        static_cast<float>(blue / weight / 255.0),
    };
}

} // namespace oa::app
