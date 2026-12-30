// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Writes the manual's pictures of the first-run setup. Not a test. Each is
// a window of a size, laid out as the setup lays itself out there
// (first_run::setup_frame) and drawn at that scale.
// Usage: oa-ui-first-run-pictures DIRECTORY

#include "oa/ui/first_run/first_run.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/png.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/ui/engine_settings/challenge.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace paint = oa::ui::paint;
namespace png = oa::formats::png;
namespace renderer = oa::ui::frontend_renderer;
namespace text_font = oa::platform::text_font;

constexpr int32_t kWidth = 1280;
constexpr int32_t kHeight = 720;

/// A smooth canvas drawn with the bundled fonts, at a scale of the point size.
struct Picture {
    int32_t width{};  ///< canvas pixels
    int32_t height{}; ///< canvas pixels
    int32_t points_width{};
    int32_t points_height{};
    paint::Canvas pixels;
    paint::Painter painter;
    oa::ui::kit::Canvas canvas{.tones = &oa::ui::kit::olive_tones};
    oa::ui::kit::Fonts fonts{};

    Picture(text_font::FontStack* modern, int32_t point_width, int32_t point_height, int32_t scale)
        : width(std::max(point_width, int32_t{1}) * std::max(scale, int32_t{100}) / 100),
          height(std::max(point_height, int32_t{1}) * std::max(scale, int32_t{100}) / 100),
          points_width(point_width), points_height(point_height),
          pixels(paint::make_canvas(width, height)), painter(pixels) {
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = modern;
        canvas.smooth.scale_percent = std::max(scale, int32_t{100});
        fonts.modern = modern;
        canvas.fonts = &fonts;
    }

    /// A window's whole canvas, with the setup's frame drawn from its top left.
    ///
    /// @param modern the bundled fonts
    /// @param frame the setup's frame on the window
    /// @param pixel_width the window's width, in pixels
    /// @param pixel_height the window's height, in pixels
    Picture(
        text_font::FontStack* modern,
        const oa::ui::kit::Frame& frame,
        int32_t pixel_width,
        int32_t pixel_height
    )
        : width(std::max(pixel_width, int32_t{1})), height(std::max(pixel_height, int32_t{1})),
          points_width(frame.area.width), points_height(frame.area.height),
          pixels(paint::make_canvas(width, height)), painter(pixels) {
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = modern;
        canvas.smooth.scale_percent = std::max(frame.scale_percent, int32_t{100});
        fonts.modern = modern;
        canvas.fonts = &fonts;
        // The pixels the frame leaves at the right and bottom are the window's face.
        painter.fill_rect({0, 0, width, height}, paint::Rgba{0x1b, 0x1e, 0x19, 255});
    }
};

/// Writes a picture over a dark ground, so a clear pixel keeps that ground.
///
/// @param picture the canvas
/// @param path the file
/// @return true when it was written
bool write_png(const Picture& picture, const std::filesystem::path& path) {
    std::vector<uint8_t> rows;
    rows.resize(
        static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height) * 3
    );
    constexpr uint8_t kGroundR = 0x2a;
    constexpr uint8_t kGroundG = 0x30;
    constexpr uint8_t kGroundB = 0x24;
    for (int32_t y = 0; y < picture.height; ++y) {
        for (int32_t x = 0; x < picture.width; ++x) {
            const paint::Rgba pixel = paint::pixel_at(picture.pixels, x, y);
            const uint32_t cover = pixel.a;
            const uint32_t keep = 255U - cover;
            const std::size_t at =
                (static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.width) +
                 static_cast<std::size_t>(x)) *
                3;
            rows[at] = static_cast<uint8_t>((pixel.r * cover + kGroundR * keep) / 255U);
            rows[at + 1] = static_cast<uint8_t>((pixel.g * cover + kGroundG * keep) / 255U);
            rows[at + 2] = static_cast<uint8_t>((pixel.b * cover + kGroundB * keep) / 255U);
        }
    }
    png::Header header;
    header.width = static_cast<uint32_t>(picture.width);
    header.height = static_cast<uint32_t>(picture.height);
    header.bit_depth = 8;
    header.color_type = png::ColorType::rgb;
    std::vector<uint8_t> file;
    if (!png::write(png::Image{header, {}, rows}, &file))
        return false;
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    return static_cast<bool>(output);
}

/// An icon kept alive for the canvas that draws it.
struct Icon {
    std::vector<uint8_t> pixels{};
    renderer::RgbaPicture picture{};
};

/// Reads a PNG as 8-bit RGBA.
///
/// @param path the file
/// @param[out] icon the picture; unchanged when the file cannot be read
/// @return true when the picture has pixels
bool decode_png(const std::filesystem::path& path, Icon* icon) {
    std::ifstream input(path, std::ios::binary);
    const std::vector<uint8_t> file(
        (std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>()
    );
    if (!input || file.empty())
        return false;
    png::Messages messages;
    png::Info info;
    if (!png::read_info(file, messages, &info))
        return false;
    const png::Header& header = info.header;
    if (header.width == 0 || header.height == 0 || header.width > 4096 || header.height > 4096)
        return false;
    png::Transforms transforms;
    transforms.strip_16 = header.bit_depth == 16;
    transforms.unpack = header.bit_depth < 8;
    const std::size_t stride = png::row_bytes(header, transforms);
    if (stride == 0 || header.height > std::numeric_limits<std::size_t>::max() / stride)
        return false;
    std::vector<uint8_t> rows(static_cast<std::size_t>(header.height) * stride);
    const png::Progress progress = png::read_image(file, info, transforms, messages, rows);
    if (progress != png::Progress::rows && progress != png::Progress::end)
        return false;
    const auto channels = png::channel_count(header.color_type);
    if (channels == 0)
        return false;
    Icon decoded;
    decoded.pixels.resize(
        static_cast<std::size_t>(header.width) * static_cast<std::size_t>(header.height) * 4U
    );
    for (uint32_t y = 0; y < header.height; ++y) {
        for (uint32_t x = 0; x < header.width; ++x) {
            const uint8_t* sample = rows.data() + static_cast<std::size_t>(y) * stride +
                                    static_cast<std::size_t>(x) * channels;
            uint8_t* pixel =
                decoded.pixels.data() + (static_cast<std::size_t>(y) * header.width + x) * 4U;
            switch (header.color_type) {
            case png::ColorType::grey:
                pixel[0] = pixel[1] = pixel[2] = sample[0];
                pixel[3] = 255;
                break;
            case png::ColorType::grey_alpha:
                pixel[0] = pixel[1] = pixel[2] = sample[0];
                pixel[3] = sample[1];
                break;
            case png::ColorType::rgb:
                pixel[0] = sample[0];
                pixel[1] = sample[1];
                pixel[2] = sample[2];
                pixel[3] = 255;
                break;
            case png::ColorType::rgb_alpha:
                pixel[0] = sample[0];
                pixel[1] = sample[1];
                pixel[2] = sample[2];
                pixel[3] = sample[3];
                break;
            case png::ColorType::palette: {
                const png::Rgb colour =
                    sample[0] < info.palette_entries ? info.palette[sample[0]] : png::Rgb{};
                pixel[0] = colour.r;
                pixel[1] = colour.g;
                pixel[2] = colour.b;
                pixel[3] = 255;
                break;
            }
            }
        }
    }
    decoded.picture.width = header.width;
    decoded.picture.height = header.height;
    decoded.picture.pixels = decoded.pixels;
    *icon = std::move(decoded);
    icon->picture.pixels = icon->pixels;
    return true;
}

/// Paints a picture into the window, centred when it is smaller.
///
/// @param picture the canvas
/// @param path the file
/// @return true when the picture covered the canvas
bool paint_backing(Picture& picture, const std::filesystem::path& path) {
    Icon icon;
    if (!decode_png(path, &icon))
        return false;
    const int32_t src_w = static_cast<int32_t>(icon.picture.width);
    const int32_t src_h = static_cast<int32_t>(icon.picture.height);
    if (src_w <= 0 || src_h <= 0)
        return false;
    const int32_t left = std::max((picture.width - src_w) / 2, 0);
    const int32_t top = std::max((picture.height - src_h) / 2, 0);
    for (int32_t y = 0; y < src_h && top + y < picture.height; ++y) {
        for (int32_t x = 0; x < src_w && left + x < picture.width; ++x) {
            const std::size_t from =
                (static_cast<std::size_t>(y) * icon.picture.width + static_cast<std::size_t>(x)) *
                4U;
            const std::size_t to =
                (static_cast<std::size_t>(top + y) * static_cast<std::size_t>(picture.width) +
                 static_cast<std::size_t>(left + x)) *
                4U;
            picture.pixels.rgba[to] = icon.pixels[from];
            picture.pixels.rgba[to + 1] = icon.pixels[from + 1];
            picture.pixels.rgba[to + 2] = icon.pixels[from + 2];
            picture.pixels.rgba[to + 3] = 255;
        }
    }
    return true;
}

/// Walks up from a directory until a relative path is a file.
///
/// @param start where the walk begins
/// @param relative the file sought under each directory
/// @return the file; empty when none of the directories holds it
std::filesystem::path
climb_for(std::filesystem::path start, const std::filesystem::path& relative) {
    std::error_code ignored;
    for (int32_t step = 0; step < 12 && !start.empty(); ++step) {
        const std::filesystem::path candidate = start / relative;
        if (std::filesystem::is_regular_file(candidate, ignored))
            return candidate;
        const std::filesystem::path parent = start.parent_path();
        if (parent == start)
            break;
        start = parent;
    }
    return {};
}

/// A branding picture. The compiler records this file relative to the build
/// directory, so that path does not name the repository when the tool runs.
///
/// @param file_name the file under branding/
/// @return the file; empty when it cannot be found
std::filesystem::path branding_file(std::string_view file_name) {
    const std::filesystem::path relative = std::filesystem::path("branding") / file_name;
    std::error_code ignored;
    const std::filesystem::path from_here =
        climb_for(std::filesystem::current_path(ignored), relative);
    if (!from_here.empty())
        return from_here;
    return climb_for(text_font::bundled_font_directory(), relative);
}

/// Where the main menu's OA buttons sit in a 1280×720 window.
///
/// The menu's picture is 640 by 480. Letterboxed by the taller fit it is
/// drawn at one and a half, 960 wide, with 160-point bars. The buttons sit
/// on the picture's bottom right, 48 points square and 12 in from the edges.
struct MenuButtons {
    oa::ui::kit::Rect library{};
    oa::ui::kit::Rect settings{};
};

MenuButtons menu_buttons() {
    constexpr int32_t kMenuWidth = 640;
    constexpr int32_t kMenuHeight = 480;
    constexpr int32_t kButton = 48;
    constexpr int32_t kInset = 12;
    constexpr int32_t kButtonGap = 12;
    constexpr int32_t kBar = (kWidth - kMenuWidth * 3 / 2) / 2;
    const auto presented = [](int32_t along) { return kBar + along * 3 / 2; };
    const int32_t side = kButton * 3 / 2;
    const int32_t settings_x = kMenuWidth - kInset - kButton;
    const int32_t settings_y = kMenuHeight - kInset - kButton;
    const int32_t library_x = settings_x - kButtonGap - kButton;
    MenuButtons buttons;
    buttons.library = {presented(library_x), settings_y * 3 / 2, side, side};
    buttons.settings = {presented(settings_x), settings_y * 3 / 2, side, side};
    return buttons;
}

/// Two OA buttons inside a frame, so the buttons step stays on the canvas.
///
/// @param width the frame's width, in points
/// @param height the frame's height, in points
/// @return the buttons
MenuButtons menu_buttons_for(int32_t width, int32_t height) {
    constexpr int32_t kButton = 48;
    constexpr int32_t kInset = 12;
    constexpr int32_t kGap = 12;
    MenuButtons buttons;
    const int32_t side = std::min(kButton, std::max(height / 6, int32_t{16}));
    buttons.settings = {
        std::max(width - kInset - side, int32_t{0}),
        std::max(height - kInset - side, int32_t{0}),
        side,
        side
    };
    buttons.library = {
        std::max(buttons.settings.x - kGap - side, int32_t{0}), buttons.settings.y, side, side
    };
    return buttons;
}

/// The frame the setup lays out in on a window, as the pre-game window lays
/// it out: on the smooth form, never below the density.
///
/// @param width the window's width, in its points
/// @param height the window's height, in its points
/// @param density the window's pixels a point
/// @param interface_percent the Interface size setting, in percent; 0 is the
/// size it starts with
/// @return the frame
oa::ui::kit::Frame
window_frame(int32_t width, int32_t height, int32_t density, int32_t interface_percent = 0) {
    if (interface_percent > 0) {
        oa::ui::kit::Viewport canvas;
        canvas.width = width * density;
        canvas.height = height * density;
        return oa::ui::first_run::setup_frame(
            oa::ui::kit::layer_viewport(canvas, interface_percent), interface_percent
        );
    }
    return oa::ui::first_run::setup_frame(width * density, height * density, density * 100, true);
}

/// A rectangle of window pixels in a frame's points.
///
/// @param pixels the rectangle, in window pixels
/// @param frame the frame
/// @return the rectangle, in the frame's points
oa::ui::kit::Rect in_points(const oa::ui::kit::Rect& pixels, const oa::ui::kit::Frame& frame) {
    const int32_t percent = std::max(frame.scale_percent, int32_t{1});
    return {
        pixels.x * 100 / percent,
        pixels.y * 100 / percent,
        pixels.width * 100 / percent,
        pixels.height * 100 / percent,
    };
}

oa::ui::first_run::Card
language_card(std::string tag, std::string own, std::string english, bool current) {
    oa::ui::first_run::Card card;
    card.tag = std::move(tag);
    card.own_name = std::move(own);
    card.english_name = std::move(english);
    card.kind = oa::ui::first_run::CardKind::built_in;
    card.current = current;
    return card;
}

oa::ui::first_run::Session language_session(bool offline) {
    oa::ui::first_run::Session session;
    session.model.step = oa::ui::first_run::Step::language;
    session.model.cards.push_back(language_card("en", "English", "English", true));
    session.model.cards.push_back(language_card("de", "Deutsch", "German", false));
    session.model.cards.push_back(language_card("es", "Español", "Spanish", false));
    session.model.cards.push_back(language_card("fr", "Français", "French", false));
    session.model.cards.push_back(language_card("it", "Italiano", "Italian", false));
    oa::ui::first_run::Card pack;
    pack.tag = "eo";
    pack.own_name = "Esperanto";
    pack.english_name = "Esperanto";
    pack.kind = oa::ui::first_run::CardKind::pack;
    pack.size_text = "1.2 MB";
    if (offline) {
        pack.pack = oa::ui::first_run::PackState::offline;
        session.model.catalogue = oa::ui::first_run::CatalogueNote::unread;
    }
    session.model.cards.push_back(std::move(pack));
    session.carousel.selected = 0;
    oa::ui::first_run::bind(session);
    session.model.sample_own = "English";
    session.model.sample_english = "English";
    session.model.sample_engine = {1, 0, 0};
    session.model.sample_games.rows[0].version = "3.1c";
    return session;
}

oa::ui::first_run::Session game_session() {
    oa::ui::first_run::Session session = language_session(false);
    session.model.walk = oa::ui::first_run::Walk::setup;
    session.model.leave = oa::ui::first_run::Leave::quit;
    session.model.step = oa::ui::first_run::Step::game;
    oa::ui::first_run::GameSource fuller;
    fuller.token = "full";
    fuller.title = "setup_total_annihilation.exe";
    fuller.detail = "~/Downloads";
    fuller.mark = oa::ui::first_run::SourceMark::gog;
    fuller.bytes = 970'000'000;
    fuller.chips.push_back({.name = "Total Annihilation 3.1c", .bytes = 219'000'000});
    fuller.chips.push_back({.name = "Campaign", .bytes = 175'000'000});
    fuller.chips.push_back({.name = "Core Contingency", .bytes = 297'000'000});
    fuller.chips.push_back({.name = "Battle Tactics", .bytes = 195'000'000});
    fuller.chips.push_back({.name = "Music", .bytes = 84'000'000});
    oa::ui::first_run::GameSource thinner;
    thinner.token = "thin";
    thinner.title = "setup_total_annihilation_2.exe";
    thinner.detail = "~/Downloads";
    thinner.mark = oa::ui::first_run::SourceMark::gog;
    thinner.bytes = 303'000'000;
    thinner.chips.push_back({.name = "Total Annihilation 3.1c", .bytes = 219'000'000});
    thinner.chips.push_back({.name = "Music", .bytes = 84'000'000});
    oa::ui::first_run::GameOffer& offer = session.model.games[0];
    offer.token = "totala";
    offer.name = "Total Annihilation";
    offer.title = "Locate Total Annihilation Game Files";
    offer.offered = true;
    offer.sources.push_back(std::move(fuller));
    offer.sources.push_back(std::move(thinner));
    offer.source = 0;
    oa::ui::first_run::choose_how(offer, oa::ui::first_run::How::copy);
    return session;
}

/// The game step on a first start: both games ticked, the first copied from
/// the fuller installer and the second played from its own folder.
///
/// @return the session
oa::ui::first_run::Session two_games_session() {
    oa::ui::first_run::Session session = game_session();
    session.model.games[0].ways = true;
    session.model.games[0].demo_offered = true;
    oa::ui::first_run::GameOffer& second = session.model.games[1];
    second.token = "kingdoms";
    second.name = "Total Annihilation: Kingdoms";
    second.offered = true;
    second.ways = true;
    second.demo_offered = true;
    second.folder = "~/Games/Total Annihilation Kingdoms";
    oa::ui::first_run::choose_how(second, oa::ui::first_run::How::locate);
    return session;
}

/// A part of a game, with its size.
struct PartSize {
    const char* name{};
    uint64_t bytes{};
};

/// The parts of Kingdoms' disk image, in the order they are copied.
constexpr PartSize kKingdomsParts[] = {
    {"Total Annihilation: Kingdoms", 372'000'000},
    {"Iron Plague", 153'000'000},
    {"The Boneyards and the Darien Crusades", 16'000'000},
    {"Movies", 389'000'000},
    {"Music", 81'000'000},
    {"Extra maps", 14'000'000},
    {"Atlas of Darien", 9'000'000},
};

/// Kingdoms' disk image with all its parts, as a place to copy from.
///
/// @return the place
oa::ui::first_run::GameSource kingdoms_image() {
    oa::ui::first_run::GameSource image;
    image.title = "total_annihilation_kingdoms_2.0.0.4.dmg";
    image.detail = "~/Downloads";
    image.mark = oa::ui::first_run::SourceMark::disc;
    image.bytes = 1'034'000'000;
    for (const PartSize& part : kKingdomsParts)
        image.chips.push_back({.name = part.name, .bytes = part.bytes});
    return image;
}

/// The game step of a first start with both games copied, each from the
/// fullest place there is for it.
///
/// @return the session
oa::ui::first_run::Session two_copies_session() {
    oa::ui::first_run::Session session = two_games_session();
    oa::ui::first_run::GameOffer& first = session.model.games[0];
    first.sources.resize(1);
    first.sources[0].bytes = 1'040'000'000;
    first.sources[0].chips.push_back({.name = "Units from the developer", .bytes = 200'000});
    first.sources[0].chips.push_back({.name = "Tilesets from the developer", .bytes = 70'000'000});
    oa::ui::first_run::GameOffer& second = session.model.games[1];
    second.folder.clear();
    second.sources.push_back(kingdoms_image());
    second.source = 0;
    oa::ui::first_run::choose_how(second, oa::ui::first_run::How::copy);
    return session;
}

/// The game step of the Library's Install of Kingdoms, with its disk image found.
///
/// @return the session
oa::ui::first_run::Session kingdoms_game_session() {
    oa::ui::first_run::Session session;
    session.model.step = oa::ui::first_run::Step::game;
    session.model.walk = oa::ui::first_run::Walk::install;
    session.model.leave = oa::ui::first_run::Leave::cancel;
    oa::ui::first_run::GameOffer& offer = session.model.games[1];
    offer.token = "kingdoms";
    offer.name = "Total Annihilation: Kingdoms";
    offer.title = "Locate Total Annihilation: Kingdoms Game Files";
    offer.offered = true;
    offer.ways = true;
    offer.demo_offered = true;
    offer.sources.push_back(kingdoms_image());
    offer.source = 0;
    oa::ui::first_run::choose_how(offer, oa::ui::first_run::How::copy);
    return session;
}

/// The copying step from Kingdoms' disk image: its films copy after three
/// finished parts, or every part has been checked.
///
/// @param checked the copy has been checked
/// @return the session
oa::ui::first_run::Session kingdoms_copying_session(bool checked) {
    oa::ui::first_run::Session session = kingdoms_game_session();
    session.model.step = oa::ui::first_run::Step::copying;
    oa::ui::first_run::CopyView& copy = session.model.copy;
    copy.title = "Copying Total Annihilation: Kingdoms";
    copy.destination = "To Documents › Open Annihilation › Kingdoms";
    copy.from = "total_annihilation_kingdoms_2.0.0.4.dmg";
    copy.ready_title = "Total Annihilation: Kingdoms is ready";
    copy.done = checked ? 1000 : 712;
    copy.whole = 1000;
    copy.running = !checked;
    copy.checked = checked;
    copy.overall = checked ? "1.03 GB copied" : "736 MB of 1.03 GB · 71%";
    if (checked)
        copy.verdict = "All files match";
    else
        copy.remaining = "a few seconds left";
    constexpr std::size_t kCopying = 3;
    for (std::size_t at = 0; at < std::size(kKingdomsParts); ++at) {
        oa::ui::first_run::CopyBundle part;
        part.name = kKingdomsParts[at].name;
        part.bytes = kKingdomsParts[at].bytes;
        part.whole = 1000;
        if (checked || at < kCopying) {
            part.phase = oa::ui::first_run::CopyPhase::done;
            part.done = 1000;
        } else if (at == kCopying) {
            part.phase = oa::ui::first_run::CopyPhase::copying;
            part.bytes_done = 195'000'000;
            part.done = 501;
        }
        copy.bundles.push_back(std::move(part));
    }
    return session;
}

/// The copying step from the fuller installer the game step chose, with its
/// five bundles. While it copies, two bundles are done beside the one copying.
/// Once the check is done Music's row says which tracks the installer held.
///
/// @param checked the copy has been checked
/// @return the session
oa::ui::first_run::Session copying_session(bool checked) {
    oa::ui::first_run::Session session = game_session();
    session.model.step = oa::ui::first_run::Step::copying;
    oa::ui::first_run::CopyView& copy = session.model.copy;
    copy.from = "setup_total_annihilation.exe";
    copy.ready_title = "Total Annihilation is ready";
    copy.done = checked ? 1000 : 505;
    copy.whole = 1000;
    copy.running = !checked;
    copy.checked = checked;
    copy.overall = checked ? "970 MB copied" : "490 MB of 970 MB · 50%";
    if (!checked)
        copy.remaining = "about a minute left";
    constexpr std::size_t kCopying = 2;
    constexpr std::size_t kMusic = 4;
    const std::vector<oa::ui::first_run::SourceChip> parts =
        session.model.games[0].sources.front().chips;
    for (std::size_t at = 0; at < parts.size(); ++at) {
        oa::ui::first_run::CopyBundle bundle;
        bundle.name = parts[at].name;
        bundle.bytes = parts[at].bytes;
        bundle.whole = 1000;
        if (checked || at < kCopying) {
            bundle.phase = oa::ui::first_run::CopyPhase::done;
            bundle.done = 1000;
            bundle.note = checked && at == kMusic;
            bundle.amount = bundle.note ? "17 of 18 tracks" : "";
        } else if (at == kCopying) {
            bundle.phase = oa::ui::first_run::CopyPhase::copying;
            bundle.bytes_done = 96'000'000;
            bundle.done = 323;
        }
        copy.bundles.push_back(std::move(bundle));
    }
    if (checked) {
        copy.verdict = "All files match";
        session.copy_continue_ms = 3000;
    }
    return session;
}

/// The copying step stopped by a changed install: the folder chosen holds an
/// archive of the base game and one of Core Contingency at other sizes, so
/// the step asks where to copy from instead.
///
/// @return the session
oa::ui::first_run::Session changed_session() {
    oa::ui::first_run::Session session = copying_session(false);
    oa::ui::first_run::CopyView& copy = session.model.copy;
    copy.from = "TotalA";
    copy.running = false;
    copy.remaining.clear();
    copy.overall.clear();
    copy.done = 0;
    for (oa::ui::first_run::CopyBundle& bundle : copy.bundles) {
        bundle.phase = oa::ui::first_run::CopyPhase::waiting;
        bundle.amount.clear();
        bundle.done = 0;
    }
    copy.changed = {
        {"rev31.gp3", "Total Annihilation 3.1c", 5604424, 5481280},
        {"ccdata.ccx", "Core Contingency", 26214713, 25871597},
    };
    return session;
}

/// The check Core Prime asks for before it hands out a demo.
///
/// @return the question
oa::ui::kit::Question person_check() {
    oa::ui::engine_settings::ChallengeWindow window;
    window.registry_name = "Core Prime";
    window.code = "HXQ7-4KP2";
    window.address = "downloads.example.net/verify";
    return oa::ui::engine_settings::challenge_question(window);
}

void draw_step(
    Picture& picture,
    const oa::ui::first_run::Session& session,
    const oa::ui::kit::Frame& frame,
    const renderer::RgbaPicture& icon
) {
    picture.canvas.icon = icon;
    picture.canvas.smooth.scale_percent = std::max(frame.scale_percent, int32_t{100});
    picture.fonts.size_class = frame.size_class;
    const auto scene = oa::ui::first_run::lay_out(session, frame, &picture.fonts);
    oa::ui::first_run::draw(picture.canvas, scene, session);
}

/// The visible part of an icon, so the header mark fills its square.
///
/// @param icon the decoded file
/// @return the cropped picture; the whole icon when nothing is transparent
Icon visible_icon(const Icon& icon) {
    const uint32_t width = icon.picture.width;
    const uint32_t height = icon.picture.height;
    if (width == 0 || height == 0 ||
        icon.pixels.size() < static_cast<std::size_t>(width) * height * 4U)
        return icon;
    uint32_t left = width;
    uint32_t top = height;
    uint32_t right = 0;
    uint32_t bottom = 0;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const uint8_t alpha = icon.pixels[(static_cast<std::size_t>(y) * width + x) * 4U + 3U];
            if (alpha == 0)
                continue;
            left = std::min(left, x);
            top = std::min(top, y);
            right = std::max(right, x + 1);
            bottom = std::max(bottom, y + 1);
        }
    }
    if (left >= right || top >= bottom)
        return icon;
    Icon part;
    part.pixels.resize(static_cast<std::size_t>(right - left) * (bottom - top) * 4U);
    const uint32_t part_width = right - left;
    for (uint32_t y = top; y < bottom; ++y) {
        const std::size_t from = (static_cast<std::size_t>(y) * width + left) * 4U;
        const std::size_t to = static_cast<std::size_t>(y - top) * part_width * 4U;
        std::copy_n(
            icon.pixels.begin() + static_cast<std::ptrdiff_t>(from),
            part_width * 4U,
            part.pixels.begin() + static_cast<std::ptrdiff_t>(to)
        );
    }
    part.picture.width = part_width;
    part.picture.height = bottom - top;
    part.picture.pixels = part.pixels;
    return part;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: oa-ui-first-run-pictures DIRECTORY [INTERFACE_TDF LANGUAGE]\n";
        return 2;
    }
    const std::filesystem::path directory(argv[1]);
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) {
        std::cerr << "could not make " << directory << '\n';
        return 1;
    }
    // The engine's words in one of its languages, English without them.
    oa::data::languages::InterfaceText catalogue;
    if (argc > 3) {
        std::ifstream words(argv[2], std::ios::binary);
        const std::string text{
            std::istreambuf_iterator<char>(words), std::istreambuf_iterator<char>()
        };
        const auto* language = oa::data::languages::find_by_tag(argv[3]);
        if (language == nullptr || !catalogue.add(text)) {
            std::cerr << "the words of " << argv[3] << " could not be read\n";
            return 1;
        }
        oa::data::languages::set_interface_language(&catalogue, *language);
    }
    auto fonts = text_font::FontStack::open(text_font::bundled_font_directory());
    if (fonts == nullptr) {
        std::cerr << "the bundled fonts could not be opened\n";
        return 1;
    }
    Icon loaded_icon;
    const bool have_icon = decode_png(branding_file("open-annihilation-256.png"), &loaded_icon);
    if (!have_icon)
        std::cerr << "pictures: the app icon could not be read\n";
    Icon app_icon = have_icon ? visible_icon(loaded_icon) : Icon{};
    app_icon.picture.pixels = app_icon.pixels;
    const renderer::RgbaPicture icon = app_icon.picture;
    // The manual's pictures are a 1280 by 720 window, whose title bar names
    // the game, so the header has no mark and no name.
    const oa::ui::kit::Frame manual = window_frame(kWidth, kHeight, 1);
    const auto in_window = [](oa::ui::first_run::Session session) {
        session.model.windowed = true;
        return session;
    };

    {
        // These three are the window before the game's language step, with a fixture pack on the carousel: two
        // windows, and full screen at 1920 by 1080, with the mark and the name.
        const struct Size {
            const char* name;
            int32_t width;
            int32_t height;
            bool windowed;
        } sizes[] = {
            {"language-640x480.png", 640, 480, true},
            {"language-1280x720.png", 1280, 720, true},
            {"language-1920x1080.png", 1920, 1080, false},
        };

        for (const Size& size : sizes) {
            const oa::ui::kit::Frame frame = window_frame(size.width, size.height, 1);
            Picture picture(fonts.get(), frame, size.width, size.height);
            oa::ui::first_run::Session session = language_session(false);
            session.model.walk = oa::ui::first_run::Walk::setup;
            session.model.leave = oa::ui::first_run::Leave::quit;
            session.model.windowed = size.windowed;
            draw_step(picture, session, frame, icon);
            if (!write_png(picture, directory / size.name))
                return 1;
        }
    }
    const auto manual_picture = [&] { return Picture(fonts.get(), manual, kWidth, kHeight); };
    {
        Picture picture = manual_picture();
        draw_step(picture, in_window(language_session(false)), manual, icon);
        if (!write_png(picture, directory / "welcome.png"))
            return 1;
    }
    {
        Picture picture = manual_picture();
        draw_step(picture, in_window(language_session(true)), manual, icon);
        if (!write_png(picture, directory / "welcome-offline.png"))
            return 1;
    }
    {
        Picture picture = manual_picture();
        auto session = in_window(language_session(false));
        session.model.step = oa::ui::first_run::Step::online;
        draw_step(picture, session, manual, icon);
        if (!write_png(picture, directory / "online.png"))
            return 1;
    }
    {
        Picture picture = manual_picture();
        // Letterbox bars are black. A captured menu smaller than the window
        // is centred on them; without one, the fallback covers this fill.
        oa::ui::kit::fill_rect(
            picture.canvas, {0, 0, manual.area.width, manual.area.height}, {0, 0, 0}
        );
        const bool backing = paint_backing(picture, directory / "menu-backing.png");
        // The buttons in the window's pixels, and in the setup's points.
        const MenuButtons buttons = menu_buttons();
        const oa::ui::kit::Rect library = in_points(buttons.library, manual);
        const oa::ui::kit::Rect settings = in_points(buttons.settings, manual);
        if (!backing) {
            oa::ui::kit::fill_rect(
                picture.canvas,
                {0, 0, manual.area.width, manual.area.height},
                oa::ui::kit::colour::panel
            );
            Icon library_icon;
            Icon settings_icon;
            const bool have_library =
                decode_png(branding_file("open-annihilation-mods-256.png"), &library_icon);
            const bool have_settings =
                decode_png(branding_file("open-annihilation-settings-256.png"), &settings_icon);
            if (!have_library || !have_settings)
                std::cerr << "pictures: an OA button icon could not be read\n";
            if (have_library)
                picture.canvas.icon = library_icon.picture;
            oa::ui::kit::OaButtonMark library_mark;
            library_mark.corner = oa::ui::kit::OaButtonCorner::count;
            library_mark.count = 2;
            oa::ui::kit::draw_menu_icon_button(
                oa::ui::kit::placed_at(picture.canvas, {library.x, library.y}),
                library.width,
                oa::ui::kit::OaButtonState::idle,
                false,
                library_mark
            );
            picture.canvas.icon = {};
            if (have_settings)
                picture.canvas.icon = settings_icon.picture;
            oa::ui::kit::draw_menu_icon_button(
                oa::ui::kit::placed_at(picture.canvas, {settings.x, settings.y}),
                settings.width,
                oa::ui::kit::OaButtonState::idle,
                false,
                {}
            );
            picture.canvas.icon = {};
        }
        oa::ui::first_run::Session session;
        session.model.step = oa::ui::first_run::Step::buttons;
        session.model.library_button = library;
        session.model.settings_button = settings;
        session.model.library_count = 2;
        session.pulse_ms = 400;
        draw_step(picture, session, manual, icon);
        if (!write_png(picture, directory / "buttons.png"))
            return 1;
    }
    for (const bool small : {false, true}) {
        const oa::ui::kit::Frame frame = small ? window_frame(640, 480, 1) : manual;
        Picture picture(fonts.get(), frame, small ? 640 : kWidth, small ? 480 : kHeight);
        draw_step(picture, in_window(two_games_session()), frame, icon);
        if (!write_png(picture, directory / (small ? "games-640x480.png" : "games.png")))
            return 1;
    }
    {
        Picture picture = manual_picture();
        draw_step(picture, in_window(game_session()), manual, icon);
        if (!write_png(picture, directory / "game.png"))
            return 1;
    }
    {
        Picture picture = manual_picture();
        draw_step(picture, in_window(copying_session(false)), manual, icon);
        if (!write_png(picture, directory / "copying.png"))
            return 1;
    }
    {
        Picture picture = manual_picture();
        draw_step(picture, in_window(copying_session(true)), manual, icon);
        if (!write_png(picture, directory / "check.png"))
            return 1;
    }
    {
        const std::pair<const char*, oa::ui::first_run::Session> kingdoms[] = {
            {"kingdoms-game.png", kingdoms_game_session()},
            {"kingdoms-copying.png", kingdoms_copying_session(false)},
            {"kingdoms-check.png", kingdoms_copying_session(true)},
        };
        for (const auto& [name, session] : kingdoms) {
            Picture picture = manual_picture();
            draw_step(picture, in_window(session), manual, icon);
            if (!write_png(picture, directory / name))
                return 1;
        }
    }
    {
        Picture picture = manual_picture();
        auto checked = two_games_session();
        for (auto& offer : checked.model.games) {
            offer.sources.clear();
            offer.folder.clear();
            oa::ui::first_run::tick(offer, false);
        }
        oa::ui::first_run::choose_how(checked.model.games[0], oa::ui::first_run::How::demo);
        checked.model.games[0].demo_downloading = true;
        checked.model.games[0].demo_line = "41%";
        checked.model.check = person_check();
        draw_step(picture, in_window(checked), manual, icon);
        if (!write_png(picture, directory / "person-check.png"))
            return 1;
    }
    {
        Picture picture = manual_picture();
        draw_step(picture, in_window(changed_session()), manual, icon);
        if (!write_png(picture, directory / "changed.png"))
            return 1;
    }

    // Every step in windows of the sizes a window is checked at, and at twice
    // the density. Quit is a first start. Skip is a re-run.
    const struct Size {
        int32_t width;
        int32_t height;
        int32_t density;
        const char* folder;
        /// The Interface size setting, in percent; 0 is the size it starts with.
        int32_t interface_percent{};
    } sizes[] = {
        {640, 480, 1, "640x480"},
        {1280, 720, 1, "1280x720"},
        {1344, 838, 1, "1344x838"},
        {1920, 1080, 1, "1920x1080"},
        {2560, 1080, 1, "2560x1080"},
        {852, 393, 1, "phone"},
        {640, 480, 2, "640x480-2x"},
        {1280, 720, 2, "1280x720-2x"},
        {1344, 838, 2, "1344x838-2x"},
        {640, 480, 1, "640x480-at-100", 100},
        {1920, 1080, 1, "1920x1080-at-100", 100},
        {2560, 1080, 1, "2560x1080-at-100", 100},
        {640, 480, 1, "640x480-at-200", 200},
        {1920, 1080, 1, "1920x1080-at-200", 200},
        {2560, 1080, 1, "2560x1080-at-200", 200},
    };

    for (const Size& size : sizes) {
        const std::filesystem::path folder = directory / "frames" / size.folder;
        std::filesystem::create_directories(folder, error);
        if (error)
            return 1;
        const oa::ui::kit::Frame frame =
            window_frame(size.width, size.height, size.density, size.interface_percent);
        const auto save = [&](oa::ui::first_run::Session session, const char* name) {
            session.model.windowed = true;
            Picture picture(
                fonts.get(), frame, size.width * size.density, size.height * size.density
            );
            draw_step(picture, session, frame, icon);
            return write_png(picture, folder / name);
        };
        oa::ui::first_run::Session skip_language = language_session(false);
        skip_language.model.leave = oa::ui::first_run::Leave::skip;
        oa::ui::first_run::Session quit_language = language_session(false);
        quit_language.model.walk = oa::ui::first_run::Walk::setup;
        quit_language.model.leave = oa::ui::first_run::Leave::quit;
        oa::ui::first_run::Session quit_game = game_session();
        oa::ui::first_run::Session skip_game = game_session();
        skip_game.model.leave = oa::ui::first_run::Leave::skip;
        oa::ui::first_run::Session quit_copy = copying_session(false);
        oa::ui::first_run::Session skip_copy = copying_session(false);
        skip_copy.model.leave = oa::ui::first_run::Leave::skip;
        oa::ui::first_run::Session quit_checked = copying_session(true);
        oa::ui::first_run::Session skip_online = language_session(false);
        skip_online.model.step = oa::ui::first_run::Step::online;
        skip_online.model.leave = oa::ui::first_run::Leave::skip;
        oa::ui::first_run::Session quit_online = skip_online;
        quit_online.model.walk = oa::ui::first_run::Walk::setup;
        quit_online.model.leave = oa::ui::first_run::Leave::quit;
        // The game step while Next takes no press: nothing ticked, a game
        // ticked with no folder, and a demo that is arriving.
        oa::ui::first_run::Session unticked = two_games_session();
        for (auto& offer : unticked.model.games) {
            offer.sources.clear();
            offer.folder.clear();
            oa::ui::first_run::tick(offer, false);
        }
        oa::ui::first_run::Session unlocated = unticked;
        oa::ui::first_run::tick(unlocated.model.games[0], true);
        oa::ui::first_run::Session arriving = unlocated;
        oa::ui::first_run::choose_how(arriving.model.games[0], oa::ui::first_run::How::demo);
        arriving.model.games[0].demo_downloading = true;
        arriving.model.games[0].demo_line = "41%";
        if (!save(unticked, "games-unticked.png") || !save(unlocated, "games-unlocated.png") ||
            !save(arriving, "games-demo.png") || !save(two_games_session(), "games.png"))
            return 1;
        oa::ui::first_run::Session checked = arriving;
        checked.model.check = person_check();
        if (!save(checked, "person-check.png"))
            return 1;
        // The copy of the first of two games, from its place opening to its
        // end, and the second.
        oa::ui::first_run::Session opening = kingdoms_copying_session(false);
        opening.model.copy.opening = true;
        opening.model.copy.done = 0;
        opening.model.copy.remaining.clear();
        opening.pulse_ms = 700;
        for (auto& part : opening.model.copy.bundles) {
            part.phase = oa::ui::first_run::CopyPhase::waiting;
            part.done = 0;
            part.bytes_done = 0;
        }
        oa::ui::first_run::Session first_copy = copying_session(false);
        first_copy.model.copy.games = 2;
        first_copy.model.copy.next_game = "Total Annihilation: Kingdoms";
        first_copy.model.copy.remaining = "working out the time left";
        oa::ui::first_run::Session checking = copying_session(true);
        checking.copy_continue_ms = 0;
        checking.model.copy.games = 2;
        checking.model.copy.checked = false;
        checking.model.copy.running = checking.model.copy.hashing = true;
        checking.model.copy.verdict.clear();
        checking.model.copy.overall = "Checking the files… 40%";
        checking.model.copy.done = 400;
        checking.model.copy.bundles.back().note = false;
        checking.model.copy.bundles.back().amount.clear();
        oa::ui::first_run::Session first_done = copying_session(true);
        first_done.model.copy.games = 2;
        first_done.model.copy.next_game = "Total Annihilation: Kingdoms";
        oa::ui::first_run::Session second_copy = kingdoms_copying_session(false);
        second_copy.model.walk = oa::ui::first_run::Walk::setup;
        second_copy.model.leave = oa::ui::first_run::Leave::quit;
        second_copy.model.copy.game = second_copy.model.copy.games = 2;
        if (!save(two_copies_session(), "games-copied.png") ||
            !save(opening, "copy-1-opening.png") || !save(first_copy, "copy-2-first.png") ||
            !save(checking, "copy-3-checking.png") || !save(first_done, "copy-4-ready.png") ||
            !save(second_copy, "copy-5-second.png"))
            return 1;
        const MenuButtons placed = menu_buttons_for(frame.area.width, frame.area.height);
        oa::ui::first_run::Session buttons;
        buttons.model.step = oa::ui::first_run::Step::buttons;
        buttons.model.library_button = placed.library;
        buttons.model.settings_button = placed.settings;
        buttons.model.library_count = 2;
        if (!save(skip_language, "skip-language.png") ||
            !save(quit_language, "quit-language.png") || !save(quit_game, "quit-game.png") ||
            !save(skip_game, "skip-game.png") || !save(quit_copy, "quit-copying.png") ||
            !save(skip_copy, "skip-copying.png") || !save(quit_checked, "quit-checked.png") ||
            !save(skip_online, "skip-online.png") || !save(quit_online, "quit-online.png") ||
            !save(buttons, "buttons.png") || !save(kingdoms_game_session(), "kingdoms-game.png") ||
            !save(kingdoms_copying_session(false), "kingdoms-copying.png"))
            return 1;
    }
    return 0;
}
