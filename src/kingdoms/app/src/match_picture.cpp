// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture made of a recorded battlefield: the card's, for the window or a
// run without one, and the game's own device's, which a windowless run writes
// and which every other renderer's picture is compared with.

#include "match_display.hpp"
#include "match_card.hpp"
#include "renderer_ladder.hpp"
#include "menu_controls.hpp"
#include "terrain.hpp"
#include "oa/app/shell/xrgb_conversion.hpp"

#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

using oa::ui::engine_settings::Renderer;

/// Shifts a battlefield so the side that was asked past the map is `empty`.
///
/// `from` is the unshifted picture. A panel already drawn, a desktop sample
/// other than 0, stays where it is; an empty desktop holds none.
template <typename Pixel>
void shift_asked_past(
    std::span<Pixel> into,
    const Pixel* from,
    const std::vector<uint16_t>& desktop,
    int32_t width,
    int32_t field_width,
    int32_t field_height,
    const oa::app::PastEdgeMargin& margin,
    Pixel empty
) {
    if (!margin.any())
        return;
    for (int32_t y = 0; y < field_height; ++y) {
        for (int32_t x = 0; x < field_width; ++x) {
            const auto at = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                            static_cast<std::size_t>(x);
            if (!desktop.empty() && desktop[at] != 0)
                continue;
            const int32_t from_x = x - margin.across();
            const int32_t from_y = y - margin.down();
            const bool covered =
                from_x >= 0 && from_y >= 0 && from_x < field_width && from_y < field_height;
            const auto source = static_cast<std::size_t>(from_y) * static_cast<std::size_t>(width) +
                                static_cast<std::size_t>(from_x);
            into[at] = covered ? from[source] : empty;
        }
    }
}

/// Returns the frame's sample for a window's pixel.
uint16_t packed(uint32_t colour) {
    constexpr int red = 16;
    constexpr int green = 8;
    return present::palette::pack_opaque(
        static_cast<uint8_t>(colour >> red),
        static_cast<uint8_t>(colour >> green),
        static_cast<uint8_t>(colour)
    );
}

/// Returns a pixel of the card's picture under one of the panels' blends.
uint32_t shaded(uint32_t pixel, const CardShade& part) {
    constexpr uint32_t full = 255;
    const uint32_t opacity = part.opacity;
    uint32_t mixed{};
    for (std::size_t channel = 0; channel < part.colour.size(); ++channel) {
        const auto shift = static_cast<uint32_t>(8 * (part.colour.size() - 1 - channel));
        const uint32_t under = (pixel >> shift) & full;
        const uint32_t light = under * (full - opacity) + part.colour[channel] * opacity;
        mixed |= ((light + full / 2) / full) << shift;
    }
    return mixed;
}

/// Mixes a kept picture in equal parts with a frame.
void lay_fade(present::surface::Frame& frame, const CardFade& part) {
    present::blit::Draw draw{};
    draw.source_x = std::max(0, -part.x);
    draw.source_y = std::max(0, -part.y);
    draw.source_right = std::min(part.width, frame.width() - part.x);
    draw.dest_x = part.x + draw.source_x;
    draw.dest_y = part.y + draw.source_y;
    draw.dest_bottom = std::min(part.y + part.height, frame.height());
    draw.keyed = true;
    draw.blend = present::blit::Blend::average;
    present::blit::copy_picture(frame, {part.width, part.height, part.samples.data()}, draw);
}

/// Calls `take` with the index in a kept picture and in the frame of each
/// sample it has inside the frame.
template <class Take>
void each_fade_sample(const present::surface::Frame& frame, const CardFade& part, Take&& take) {
    for (int32_t y = std::max(0, -part.y); y < std::min(part.height, frame.height() - part.y); ++y)
        for (int32_t x = std::max(0, -part.x); x < std::min(part.width, frame.width() - part.x);
             ++x) {
            const auto at = static_cast<std::size_t>(y) * static_cast<std::size_t>(part.width) +
                            static_cast<std::size_t>(x);
            if (part.samples[at] != 0)
                take(
                    at,
                    static_cast<std::size_t>(part.y + y) *
                            static_cast<std::size_t>(frame.stride()) +
                        static_cast<std::size_t>(part.x + x)
                );
        }
}

/// Leaves out of the kept pictures what the frame has drawn over since.
void drop_hidden(std::vector<CardFade>& fades, const present::surface::Frame& frame) {
    for (auto& part : fades)
        each_fade_sample(frame, part, [&](std::size_t at, std::size_t pixel) {
            if (frame.pixels()[pixel] != 0)
                part.samples[at] = 0;
        });
}

/// Writes the line that names the live renderer's view and what it was drawn from.
void report_turned(
    std::ostream& report, int32_t width, int32_t height, const TurnedPicture& turned
) {
    const auto& counts = turned.counts;
    report << (turned.from_above ? "View from above: " : "Turned view: ") << width << 'x' << height
           << " at zoom " << turned.zoom << ", " << counts.ground << " ground triangles, "
           << counts.models << " models, " << counts.sprites << " sprites, " << counts.shadows
           << " shadows, " << counts.particles << " points, " << counts.lines << " lines";
    if (counts.shaded > 0)
        report << ", " << counts.shaded << " units by a pack's shader";
    if (counts.supersample > 1)
        report << ", " << counts.supersample << 'x' << counts.supersample << " samples a pixel";
    report << ".\n";
}

/// Writes which pixels of the last turned view lie beside an edge of the
/// ground's tiles, a line for each row and a digit for four pixels: a check
/// looks for a seam there, as it does along the tiles of a view from above.
///
/// @param report where the lines go
/// @param live what drew the view, which knows the ground under its pixels
/// @param width the view's width
/// @param height its height
void report_tile_edges(
    std::ostream& report, const oa::app::LivePictureHooks& live, int32_t width, int32_t height
) {
    using Tile = std::array<int32_t, 2>;
    constexpr int32_t fixed_tile = oa::present::scene::terrain_cell_edge << 16;
    constexpr float centre = 0.5F;
    const auto across = static_cast<std::size_t>(width);
    const auto down = static_cast<std::size_t>(height);
    std::vector<std::optional<Tile>> tiles(across * down);
    for (std::size_t y = 0; y < down; ++y)
        for (std::size_t x = 0; x < across; ++x)
            if (const auto hit = live.ground_hit(
                    live.context, static_cast<float>(x) + centre, static_cast<float>(y) + centre
                )) {
                // The artwork lies by the row it is painted in, half the
                // ground's height above its place on the map.
                const int32_t painted = (*hit)[2] - (*hit)[1] / 2;
                tiles[y * across + x] = Tile{(*hit)[0] / fixed_tile, painted / fixed_tile};
            }
    std::vector<bool> beside(tiles.size());
    const auto meet = [&](std::size_t one, std::size_t other) {
        if (tiles[one] && tiles[other] && *tiles[one] != *tiles[other])
            beside[one] = beside[other] = true;
    };
    for (std::size_t y = 0; y < down; ++y)
        for (std::size_t x = 0; x < across; ++x) {
            const std::size_t at = y * across + x;
            if (x + 1 < across)
                meet(at, at + 1);
            if (y + 1 < down)
                meet(at, at + across);
        }
    constexpr std::size_t digit_pixels = 4;
    constexpr std::string_view digits = "0123456789abcdef";
    for (std::size_t y = 0; y < down; ++y) {
        report << "Tile edges: ";
        for (std::size_t x = 0; x < across; x += digit_pixels) {
            std::size_t digit = 0;
            for (std::size_t bit = 0; bit < digit_pixels; ++bit)
                digit = digit * 2 + (x + bit < across && beside[y * across + x + bit] ? 1U : 0U);
            report << digits[digit];
        }
        report << '\n';
    }
}

/// Returns what drew a turned view, as the report calls it.
std::string_view turned_backend(const TurnedPicture& turned) noexcept {
    return turned.counts.by_processor ? "CPU depth fallback" : "live GPU";
}

/// Draws a map's bare ground from another side, for a check.
///
/// @param live the renderer that turns a view
/// @param profile the ground's colours and its cells
/// @param match its number
/// @param camera the map pixel at the picture's top left, seen from above
/// @param width the picture's width
/// @param height its height
/// @return the picture; throws std::runtime_error where there is none
TurnedPicture turned_ground(
    const oa::app::LivePictureHooks& live,
    const oa::present::GameRenderProfile& profile,
    uint64_t match,
    std::pair<int32_t, int32_t> camera,
    int32_t width,
    int32_t height
) {
    if (live.draw == nullptr || !live.ready(live.context, nullptr))
        throw std::runtime_error("This build cannot turn the terrain.");
    oa::app::LivePlace place{};
    place.terrain = profile.terrain;
    place.pose = {check_yaw, check_pitch, true};
    place.corner = {static_cast<double>(camera.first), static_cast<double>(camera.second)};
    place.width = width;
    place.height = height;
    const auto prepared = live.prepare(live.context, place);
    if (!prepared)
        throw std::runtime_error("The turned terrain has no view.");
    const oa::present::scene::Frame bare{};
    oa::app::LiveView view{};
    view.frame = &bare;
    view.profile = &profile;
    view.match = match;
    view.camera = *prepared;
    view.width = width;
    view.height = height;
    view.name = "kingdoms";
    view.pack_effects = true;
    TurnedPicture turned;
    turned.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    std::string reason;
    if (live.draw(live.context, view, turned.pixels, turned.counts, reason) !=
        oa::app::LiveStop::none)
        throw std::runtime_error("The turned terrain could not be drawn: " + reason);
    turned.drawn = true;
    return turned;
}

/// Returns a frame's pixels as 32-bit words in one of the two colours a
/// 1-5-5-5 sample is shown in.
std::vector<uint32_t>
expanded(const present::surface::Frame& frame, oa::app::FramePixelFormat shown) {
    std::vector<uint32_t> pixels(static_cast<std::size_t>(frame.pixel_count()));
    oa::app::convert_frame_xrgb_rect(
        reinterpret_cast<const uint8_t*>(frame.pixels()),
        static_cast<std::size_t>(frame.stride()) * sizeof(uint16_t),
        shown,
        {},
        0,
        0,
        static_cast<uint32_t>(frame.width()),
        static_cast<uint32_t>(frame.height()),
        reinterpret_cast<uint8_t*>(pixels.data()),
        static_cast<std::size_t>(frame.width()) * sizeof(uint32_t),
        nullptr,
        nullptr
    );
    return pixels;
}

/// Counts what the walk recorded without a place on the map; nothing where it
/// placed everything. A turned view leaves out such pictures and lines, and
/// lays such points on the map's floor.
void report_unplaced(std::ostream& report, const present::scene::KingdomsFrame& world) {
    const auto pictures = std::ranges::count_if(world.sprites, [](const auto& sprite) {
        return !sprite.world_position;
    });
    const auto lines =
        std::ranges::count_if(world.lines, [](const auto& line) { return !line.world; });
    const auto points = world.unplaced_points;
    if (pictures == 0 && lines == 0 && points == 0)
        return;
    report << "Without a place in the turned view: " << pictures << " pictures, " << lines
           << " lines, " << points << " points.\n";
}

/// Returns the battlefield's part of a frame, which starts at its top left.
LadderField battlefield(const present::surface::Frame& frame, const KingdomsGame& game) {
    return {
        std::min(std::bit_cast<int32_t>(game.map_x), frame.width()),
        std::min(std::bit_cast<int32_t>(game.map_y), frame.height()),
        game.view_x,
        game.view_y,
        {}
    };
}

} // namespace

std::optional<Renderer> GroundPicture::renderer() const {
    if (choice == nullptr || !choice->renderer)
        return std::nullopt;
    return *choice->renderer;
}

bool GroundPicture::read_moved(std::vector<uint32_t>& picture, int32_t width) const {
    if (!card.read_back(card.context, picture))
        return false;
    if (shown->past.any()) {
        const std::vector<uint32_t> from = picture;
        const auto rows = static_cast<int32_t>(picture.size() / static_cast<std::size_t>(width));
        shift_asked_past<uint32_t>(
            picture,
            from.data(),
            {},
            width,
            std::min(shown->card_width, width),
            std::min(shown->card_height, rows),
            shown->past,
            0
        );
    }
    return true;
}

void GroundPicture::settle(present::surface::Frame& frame) {
    if (!shown || shown->card_width == 0)
        return;
    std::vector<uint32_t> card_pixels(static_cast<std::size_t>(frame.pixel_count()));
    if (!read_moved(card_pixels, frame.width()))
        return;
    const int32_t right = std::min(shown->card_width, frame.width());
    const int32_t bottom = std::min(shown->card_height, frame.height());
    for (const auto& part : shown->shades)
        for (int32_t y = std::max(0, part.y); y < std::min(bottom, part.y + part.height); ++y)
            for (int32_t x = std::max(0, part.x); x < std::min(right, part.x + part.width); ++x) {
                auto& pixel = card_pixels
                    [static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width()) +
                     static_cast<std::size_t>(x)];
                pixel = shaded(pixel, part);
            }
    drop_hidden(shown->fades, frame);
    for (int32_t y = 0; y < bottom; ++y) {
        auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        const auto* from = card_pixels.data() + static_cast<std::ptrdiff_t>(y) * frame.width();
        for (int32_t x = 0; x < right; ++x)
            if (row[x] == 0)
                row[x] = shown->dimmed ? dimmed(packed(from[x])) : packed(from[x]);
    }
    for (const auto& part : shown->fades)
        lay_fade(frame, part);
    shown->card_width = 0;
    shown->card_height = 0;
    shown->past = {};
    shown->dimmed = false;
    shown->shades.clear();
    shown->fades.clear();
}

std::vector<uint32_t> GroundPicture::whole_picture(const present::surface::Frame& frame) const {
    auto whole = expanded(frame, oa::app::FramePixelFormat::rgb1555_display);
    if (!shown || shown->card_width == 0)
        return whole;
    std::vector<uint32_t> drawn(whole.size());
    if (!read_moved(drawn, frame.width()))
        return {};
    const int32_t right = std::min(shown->card_width, frame.width());
    const int32_t bottom = std::min(shown->card_height, frame.height());
    for (int32_t y = 0; y < bottom; ++y) {
        const auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        const auto first = static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width());
        for (int32_t x = 0; x < right; ++x)
            if (row[x] == 0)
                whole[first + static_cast<std::size_t>(x)] =
                    drawn[first + static_cast<std::size_t>(x)];
    }
    return whole;
}

void GroundPicture::show_ground(
    const present::surface::Frame& frame,
    const oa::present::scene::TerrainSource& ground,
    std::span<const uint16_t, 256> colours,
    std::pair<int32_t, int32_t> camera,
    std::ostream& report
) {
    namespace graphics = oa::ui::engine_settings;
    const auto asked = renderer();
    const auto mode = asked.value_or(Renderer::software);
    const bool ladder = choice != nullptr && choice->check_ladder;
    const std::vector<uint32_t> software =
        expanded(frame, oa::app::FramePixelFormat::rgb1555_display);

    // The card takes the colours as the player sees them.
    constexpr std::size_t entry_bytes = 4;
    std::array<uint8_t, 256 * entry_bytes> palette{};
    for (std::size_t i = 0; i < colours.size(); ++i) {
        const uint32_t shown_as = present::output::display_colour(colours[i]);
        for (std::size_t channel = 0; channel < 3; ++channel)
            palette[i * entry_bytes + channel] =
                static_cast<uint8_t>(shown_as >> (16 - channel * 8));
    }
    oa::present::GameRenderProfile profile{};
    profile.context = &palette;
    profile.colours = [](void* context, oa::present::PictureUse, uint8_t) {
        oa::present::ColourTables tables{};
        tables.palette = *static_cast<const decltype(palette)*>(context);
        return tables;
    };
    profile.terrain = &ground;
    const oa::present::scene::Frame bare{};
    CardView view{};
    view.frame = &bare;
    view.profile = &profile;
    view.match = ++match;
    view.width = view.view_width = frame.width();
    view.height = view.view_height = frame.height();
    view.camera_x = camera.first;
    view.camera_y = camera.second;

    if (choice != nullptr && choice->check_turned) {
        if (mode != Renderer::full_3d)
            throw std::runtime_error("The turned terrain needs a 3D renderer.");
        const auto around =
            turned_ground(choice->live, profile, view.match, camera, frame.width(), frame.height());
        pixels = around.pixels;
        report << "Renderer: " << graphics::renderer_text(mode) << " (" << turned_backend(around)
               << ")\n";
        report_turned(report, frame.width(), frame.height(), around);
        return;
    }
    for (const auto candidate : {Renderer::software, Renderer::hardware_2d, Renderer::full_3d}) {
        if (candidate != mode && (!ladder || asked))
            continue;
        std::vector<uint32_t> drawn = software;
        std::string_view how = "software";
        CardCounts counts{};
        if (candidate == Renderer::hardware_2d) {
            drawn = through_texture(software, frame.width(), frame.height());
            how = windowless_texture_name;
        } else if (candidate == Renderer::full_3d) {
            if (card.ready == nullptr || !card.ready(card.context))
                throw std::runtime_error("This build has no card to draw the ground on.");
            const auto result = card.draw(card.context, view, counts);
            if (result.stop != CardStop::none)
                throw std::runtime_error("The card could not draw the ground: " + result.reason);
            if (!card.read_back(card.context, drawn))
                throw std::runtime_error("The card's picture could not be read back.");
            how = card.name;
        }
        if (candidate == mode) {
            pixels = drawn;
            if (asked || ladder)
                report << "Renderer: " << graphics::renderer_text(mode) << " (" << how << ")\n";
            if (candidate == Renderer::full_3d)
                report_card(report, view, counts);
        }
        if (ladder)
            report_same(report, graphics::renderer_text(candidate), software, drawn);
    }
}

void MatchSoftware::note_places(std::span<const KingdomsPoint> points) {
    if (recording)
        placed.assign(points.begin(), points.end());
}

void MatchSoftware::shift_past_desktop(int32_t field_width, int32_t field_height) {
    if (!for_card || !past.any())
        return;
    field_width = std::min(field_width, frame.width());
    field_height = std::min(field_height, frame.height());
    if (field_width <= 0 || field_height <= 0)
        return;
    // The same shift as the card's picture. An empty desktop lets every sample
    // of the battlefield move, including the news. A panel is not drawn yet.
    const std::vector<uint16_t> from(frame.pixels(), frame.pixels() + frame.pixel_count());
    std::vector<uint16_t> into = from;
    shift_asked_past<uint16_t>(
        into, from.data(), {}, frame.width(), field_width, field_height, past, uint16_t{}
    );
    std::ranges::copy(into, frame.pixels());
}

void MatchSoftware::begin_picture(bool card, std::optional<CardAim> shown) {
    present::scene::clear_frame(world);
    replayed = {};
    placed.clear();
    for_card = card;
    world_shades.clear();
    world_fades.clear();
    aim = card ? shown : std::nullopt;
    if (card)
        std::fill_n(frame.pixels(), frame.pixel_count(), uint16_t{});
    recording = true;
}

void MatchSoftware::dim(bool recorded) {
    if (!recorded) {
        dim_frame(frame);
        return;
    }
    world_dims = true;
    // A zero word lets the world through, so a dimmed panel word stays marked as drawn.
    constexpr uint16_t opaque = 0x8000;
    const std::vector<uint16_t> before(frame.pixels(), frame.pixels() + frame.pixel_count());
    dim_frame(frame);
    for (std::size_t i = 0; i < before.size(); ++i)
        if (before[i])
            frame.pixels()[i] = static_cast<uint16_t>(frame.pixels()[i] | opaque);
}

void MatchSoftware::shade(const CardShade& part) {
    const int32_t colour[4]{part.colour[0], part.colour[1], part.colour[2], part.opacity};
    fill_rectangle(frame, part.x, part.y, part.width, part.height, colour, for_card);
    if (for_card)
        world_shades.push_back(part);
}

void MatchSoftware::fade(const present::surface::Frame& picture, int32_t x, int32_t y) {
    CardFade part{x, y, picture.width(), picture.height(), {}};
    part.samples.assign(picture.pixels(), picture.pixels() + picture.pixel_count());
    if (!for_card) {
        lay_fade(frame, part);
        return;
    }
    // A zero word lets the world through, so only what is drawn already mixes here.
    auto world_part = part;
    each_fade_sample(frame, part, [&](std::size_t at, std::size_t pixel) {
        (frame.pixels()[pixel] == 0 ? part : world_part).samples[at] = 0;
    });
    constexpr uint16_t opaque = 0x8000;
    lay_fade(frame, part);
    each_fade_sample(frame, part, [&](std::size_t, std::size_t pixel) {
        frame.pixels()[pixel] = static_cast<uint16_t>(frame.pixels()[pixel] | opaque);
    });
    world_fades.push_back(std::move(world_part));
}

void MatchSoftware::replay() {
    if (recording && !for_card)
        present::scene::replay_pending(world, replayed, backend, device_pictures(), pack);
}

present::scene::DevicePictures MatchSoftware::device_pictures() noexcept {
    present::scene::DevicePictures pictures{};
    pictures.context = this;
    pictures.texture = [](void* context, oa_ref32 handle) -> const present::core::SoftwareTexture& {
        return static_cast<MatchSoftware*>(context)->texture(handle);
    };
    pictures.leaf = [](void* context, oa_ref32 handle) -> const present::scene::LeafPicture& {
        const auto& known = static_cast<MatchSoftware*>(context)->leaves;
        const auto entry = known.find(handle);
        if (entry == known.end())
            ui::hud::not_implemented("recorded picture texture");
        return *entry->second;
    };
    return pictures;
}

void MatchSoftware::submit(
    oa_ref32 handle, const present::core::HandlerQuad& quad, present::scene::QuadList list
) {
    if (recording) {
        if (list == present::scene::QuadList::shroud)
            present::scene::record_shroud(world, quad, record);
        else
            present::scene::record_quad(world, list, handle, quad, record);
        // The caller may change the texture's texels as soon as this returns.
        if (list == present::scene::QuadList::layers)
            replay();
    } else if (handle)
        backend.blit_sprite(texture(handle), quad);
    else
        backend.fill_span(quad);
}

void MatchSoftware::report_shroud(std::ostream& report) const {
    const auto mixed =
        std::ranges::count_if(world.shroud, [](const auto& cell) { return cell.weighted != 0; });
    report << "Mixed shroud cells: " << mixed << ".\n";
}

CardResult MatchSoftware::draw_on_card(
    GroundPicture& picture, const KingdomsGame& match, std::ostream* report
) {
    // A negative origin is not drawn: no square of the map lies there.
    if (match.view_x < 0 || match.view_y < 0)
        ui::hud::not_implemented("battle camera");
    if (!profile || !profile->terrain)
        ui::hud::not_implemented("battle terrain");
    auto field = battlefield(frame, match);
    const auto& turned = picture.turned;
    if (turned.drawn) {
        field.width = turned.width;
        field.height = turned.height;
    } else if (aim) {
        field.width = aim->size.x;
        field.height = aim->size.y;
    }
    CardView view{};
    view.zoom = aim ? aim->zoom : 1.0F;
    view.frame = &world;
    view.profile = profile;
    view.match = picture.match;
    view.width = picture_size ? picture_size->x : frame.width();
    view.height = picture_size ? picture_size->y : frame.height();
    view.view_width = field.width;
    view.view_height = field.height;
    view.supersample = picture.supersample;
    // The record keeps its own camera. Between ticks that corner is part of
    // the way across; otherwise the match's own corner stays. A turned view
    // that failed is straightened after the walk, which can move the match's.
    constexpr uint32_t whole = 0x10000;
    const bool gliding = smooth && between < whole;
    view.camera_x = aim       ? world.view.camera_x - aim->beside.x
                    : gliding ? world.view.camera_x
                              : match.view_x;
    view.camera_y = aim       ? world.view.camera_y - aim->beside.y
                    : gliding ? world.view.camera_y
                              : match.view_y;
    if (turned.drawn) {
        if (turned.counts.on_card)
            view.kept = &picture.choice->live;
        else
            view.drawn = turned.pixels;
        view.drawn_supersample = turned.counts.supersample;
    }
    CardCounts drawn_counts{};
    auto result = picture.card.draw(picture.card.context, view, drawn_counts);
    picture.shown = BattleShown{
        Renderer::full_3d,
        field.width,
        field.height,
        past,
        std::exchange(world_dims, false),
        std::exchange(world_shades, {}),
        std::exchange(world_fades, {})
    };
    if (report != nullptr && result.stop == CardStop::none) {
        report_shroud(*report);
        *report << "Renderer: " << oa::ui::engine_settings::renderer_text(Renderer::full_3d) << " ("
                << (turned.drawn ? turned_backend(turned) : picture.card.name) << ")\n";
        if (turned.drawn) {
            report_turned(*report, view.view_width, view.view_height, turned);
            report_unplaced(*report, world);
            if (picture.tile_edges)
                report_tile_edges(*report, picture.choice->live, view.view_width, view.view_height);
        } else
            report_card(*report, view, drawn_counts);
    }
    return result;
}

void MatchSoftware::present(
    GroundPicture& picture, const ui::hud::BattleView& view, std::ostream& report
) {
    namespace graphics = oa::ui::engine_settings;
    const auto& match = view.game;
    if (match.view_x < 0 || match.view_y < 0)
        ui::hud::not_implemented("battle camera");
    const auto asked = picture.renderer();
    const auto mode = asked.value_or(Renderer::software);
    // Every renderer draws the battle from above at the map's own scale, and
    // only one of them otherwise.
    const bool ladder = picture.choice != nullptr && picture.choice->check_ladder && !aim;
    const auto compared = [&](Renderer renderer) {
        return ladder && (!asked || *asked == renderer);
    };
    auto field = battlefield(frame, match);
    if (aim) {
        field.width = aim->size.x;
        field.height = aim->size.y;
    }
    const std::vector<uint16_t> desktop(frame.pixels(), frame.pixels() + frame.pixel_count());
    field.desktop = desktop;
    const auto shows_through = [&](int32_t x, int32_t y) {
        return x < field.width && y < field.height &&
               desktop
                       [static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width()) +
                        static_cast<std::size_t>(x)] == 0;
    };
    // Lays a picture of the battlefield under the desktop.
    const auto lay_under = [&](auto&& take) {
        for (int32_t y = 0; y < field.height; ++y)
            for (int32_t x = 0; x < field.width; ++x)
                if (shows_through(x, y))
                    take(
                        static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.width()) +
                        static_cast<std::size_t>(x)
                    );
    };

    // Software's picture comes first: the others are held against it, and it
    // keeps each word as the game's writers left it, bit 15 and all.
    std::optional<present::scene::BlendMap> map;
    if (compared(Renderer::full_3d))
        map.emplace(frame.width(), frame.height());
    MatchSoftware device(frame.width(), frame.height(), backend.hooks.pixels);
    device.frame.set_clip(0, 0, field.width, field.height);
    device.backend.fast_fill = backend.fast_fill;
    present::scene::replay_pending(
        world, device.replayed, device.backend, device_pictures(), pack, map ? &*map : nullptr
    );
    std::vector<uint16_t> words = desktop;
    lay_under([&](std::size_t i) { words[i] = device.frame.pixels()[i]; });
    // The walk draws the map from the clamped view. What was asked past the
    // map is black on that side, at every zoom, and a panel already drawn
    // stays where it is. A ladder compares this picture with the card's,
    // which has no such band. A turned view stores no margin: the card draws
    // that edge the way Total Annihilation does.
    if (!ladder)
        shift_asked_past<uint16_t>(
            words,
            device.frame.pixels(),
            desktop,
            frame.width(),
            field.width,
            field.height,
            past,
            uint16_t{}
        );

    std::vector<uint32_t> card;
    if (mode == Renderer::full_3d || compared(Renderer::full_3d)) {
        if (picture.card.ready == nullptr || !picture.card.ready(picture.card.context))
            throw std::runtime_error("This build has no card to draw the battle on.");
        const auto result =
            draw_on_card(picture, match, mode == Renderer::full_3d ? &report : nullptr);
        if (result.stop != CardStop::none)
            throw std::runtime_error("The card could not draw the battle: " + result.reason);
        picture.shown.reset();
        std::vector<uint32_t> drawn(static_cast<std::size_t>(frame.pixel_count()));
        if (!picture.card.read_back(picture.card.context, drawn))
            throw std::runtime_error("The card's picture could not be read back.");
        card = expanded(frame, oa::app::FramePixelFormat::rgb1555_rgb565);
        lay_under([&](std::size_t i) { card[i] = drawn[i]; });
        // The card is the picture Full 3D keeps. The same shift as the software
        // picture, or the usual view has no band. The turned view leaves the
        // margin at zero, so the shift changes nothing.
        if (!ladder)
            shift_asked_past<uint32_t>(
                card, drawn.data(), desktop, frame.width(), field.width, field.height, past, 0
            );
    }
    std::ranges::copy(words, frame.pixels());
    const auto software = expanded(frame, oa::app::FramePixelFormat::rgb1555_rgb565);
    std::vector<uint32_t> textured;
    if (mode == Renderer::hardware_2d || compared(Renderer::hardware_2d))
        textured = through_texture(software, frame.width(), frame.height());

    if (mode != Renderer::full_3d) {
        report_shroud(report);
        if (asked || ladder)
            report << "Renderer: " << graphics::renderer_text(mode) << " ("
                   << (mode == Renderer::hardware_2d ? windowless_texture_name : "software")
                   << ")\n";
    }
    if (compared(Renderer::software))
        report_same(report, graphics::renderer_text(Renderer::software), software, software);
    if (compared(Renderer::hardware_2d))
        report_same(report, graphics::renderer_text(Renderer::hardware_2d), software, textured);
    if (map)
        report_ladder(report, compare_renderers(software, card, *map, field));

    switch (mode) {
    case Renderer::hardware_2d:
        picture.pixels = std::move(textured);
        break;
    case Renderer::full_3d:
        lay_under([&](std::size_t i) { frame.pixels()[i] = packed(card[i]); });
        picture.pixels = std::move(card);
        break;
    default:
        picture.pixels = software;
        break;
    }
}

} // namespace oa::kingdoms::app
