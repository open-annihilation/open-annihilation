// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap movie: the frame schedule, the drawing of each frame, the
// palette entry kept transparent, and the track's JSON lines.

#include "oa/present/minimap_movie.hpp"

#include "oa/core/game_state.h"
#include "oa/core/unit_def.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <tuple>

namespace oa::present::minimap_movie {
namespace {

namespace apng = oa::formats::apng;

/// Palette entries, and bytes an entry takes in the match palette.
constexpr std::size_t palette_entries = 256;
constexpr std::size_t palette_entry_bytes = 4;
/// World pixels down one side of a tile.
constexpr uint32_t tile_side = 32;
/// Tile pixels in one tile.
constexpr std::size_t tile_pixels_each = tile_side * tile_side;

/// The strip's font: 3 by 5 cells a glyph, a row of three bits per line,
/// the left cell in the highest bit.
constexpr int32_t glyph_columns = 3;
constexpr int32_t glyph_rows = 5;
/// Cells from one glyph's left edge to the next's.
constexpr int32_t glyph_advance = 4;
/// Cells above and below the text in the strip.
constexpr int32_t strip_padding = 2;
/// Cells across a player's colour swatch in the strip.
constexpr int32_t swatch_columns = 4;
/// A colour whose weighted sum 299 r + 587 g + 114 b passes this is light:
/// its commander is edged in black.
constexpr uint32_t light_colour_threshold = 160000;

struct Glyph {
    char character{};
    std::array<uint8_t, glyph_rows> rows{};
};

constexpr std::array<Glyph, 12> glyphs{{
    {'0', {0b111, 0b101, 0b101, 0b101, 0b111}},
    {'1', {0b010, 0b110, 0b010, 0b010, 0b111}},
    {'2', {0b111, 0b001, 0b111, 0b100, 0b111}},
    {'3', {0b111, 0b001, 0b011, 0b001, 0b111}},
    {'4', {0b101, 0b101, 0b111, 0b001, 0b001}},
    {'5', {0b111, 0b100, 0b111, 0b001, 0b111}},
    {'6', {0b111, 0b100, 0b111, 0b101, 0b111}},
    {'7', {0b111, 0b001, 0b010, 0b010, 0b010}},
    {'8', {0b111, 0b101, 0b111, 0b101, 0b111}},
    {'9', {0b111, 0b101, 0b111, 0b001, 0b111}},
    {':', {0b000, 0b010, 0b000, 0b010, 0b000}},
    {'T', {0b111, 0b010, 0b010, 0b010, 0b010}},
}};

/// The colours a frame draws besides the players' and the map's.
struct Wanted {
    uint8_t r{};
    uint8_t g{};
    uint8_t b{};
};

constexpr Wanted wanted_white{255, 255, 255};
constexpr Wanted wanted_yellow{255, 255, 0};
constexpr Wanted wanted_orange{255, 136, 0};
constexpr Wanted wanted_red{255, 0, 0};
constexpr Wanted wanted_dark_red{144, 0, 0};
constexpr Wanted wanted_black{0, 0, 0};
constexpr Wanted wanted_strip{24, 24, 24};
constexpr Wanted wanted_text{224, 224, 224};

/// Returns the palette entry nearest a colour, the first of equals.
///
/// @param palette the palette
/// @param wanted the colour
/// @param skip an entry not to return, or palette_entries for none
/// @return the entry's index
uint8_t
nearest(const std::array<apng::Rgb, palette_entries>& palette, Wanted wanted, std::size_t skip) {
    std::size_t best = 0;
    int64_t best_distance = std::numeric_limits<int64_t>::max();
    for (std::size_t index = 0; index < palette.size(); ++index) {
        if (index == skip)
            continue;
        const int64_t dr = int64_t{palette[index].r} - wanted.r;
        const int64_t dg = int64_t{palette[index].g} - wanted.g;
        const int64_t db = int64_t{palette[index].b} - wanted.b;
        const int64_t distance = dr * dr + dg * dg + db * db;
        if (distance < best_distance) {
            best_distance = distance;
            best = index;
        }
    }
    return static_cast<uint8_t>(best);
}

/// Returns the whole pixels of a 16.16 value, rounded down.
///
/// @param value the value
/// @return its high word, signed
int32_t whole(oa_fixed value) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(value) >> 16);
}

/// Appends a number.
///
/// @param[in,out] out the text
/// @param value the number
void append_number(std::string& out, int64_t value) {
    out.append(std::to_string(value));
}

/// Returns the length of the UTF-8 character at the start of text.
///
/// @param text the text, from the character's first byte
/// @return 1 to 4, or 0
std::size_t utf8_length(std::string_view text) {
    const auto first = static_cast<uint8_t>(text[0]);
    std::size_t length = 0;
    if (first < 0x80)
        return 1;
    if ((first & 0xe0) == 0xc0 && first >= 0xc2)
        length = 2;
    else if ((first & 0xf0) == 0xe0)
        length = 3;
    else if ((first & 0xf8) == 0xf0 && first <= 0xf4)
        length = 4;
    if (length == 0 || text.size() < length)
        return 0;
    for (std::size_t index = 1; index < length; ++index)
        if ((static_cast<uint8_t>(text[index]) & 0xc0) != 0x80)
            return 0;
    return length;
}

/// Appends text as a JSON string. A byte that does not start a UTF-8
/// character is read as the game's Latin-1 character of that code.
///
/// @param[in,out] out the line
/// @param text the text
void append_json_string(std::string& out, std::string_view text) {
    static constexpr char hex[] = "0123456789abcdef";
    out.push_back('"');
    std::size_t at = 0;
    while (at < text.size()) {
        const auto byte = static_cast<uint8_t>(text[at]);
        if (byte == '\\' || byte == '"') {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
            ++at;
            continue;
        }
        const std::size_t length = utf8_length(text.substr(at));
        if (byte < 0x20 || length == 0) {
            out.append("\\u00");
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0x0f]);
            ++at;
            continue;
        }
        out.append(text.substr(at, length));
        at += length;
    }
    out.push_back('"');
}

/// Appends a palette colour as "#rrggbb".
///
/// @param[in,out] out the line
/// @param colour the colour
void append_colour(std::string& out, const apng::Rgb& colour) {
    static constexpr char hex[] = "0123456789abcdef";
    out.append("\"#");
    for (const uint8_t part : {colour.r, colour.g, colour.b}) {
        out.push_back(hex[part >> 4]);
        out.push_back(hex[part & 0x0f]);
    }
    out.push_back('"');
}

/// Appends a speed given in hundredths as a number: 500 is 5, 250 is 2.5.
///
/// @param[in,out] out the line
/// @param hundredths the speed
void append_speed(std::string& out, uint32_t hundredths) {
    append_number(out, hundredths / 100);
    const uint32_t fraction = hundredths % 100;
    if (fraction == 0)
        return;
    out.push_back('.');
    out.push_back(static_cast<char>('0' + fraction / 10));
    if (fraction % 10 != 0)
        out.push_back(static_cast<char>('0' + fraction % 10));
}

/// Returns the type name of a unit, its FBI UnitName.
///
/// @param world the match's world
/// @param unit the unit's record
/// @return the name, empty when the type is not known
std::string_view type_name(const oa::World& world, const oa::Unit& unit) {
    const oa::UnitDef* def = oa::world_unit_def_of(&world, &unit);
    if (def == nullptr)
        return {};
    std::size_t length = 0;
    while (length < sizeof def->unit_name && def->unit_name[length] != '\0')
        ++length;
    return {def->unit_name, length};
}

/// Returns the clock text of a tick: minutes and seconds, at least two
/// digits each.
///
/// @param tick the match's tick
/// @return such as "04:14"
std::string clock_text(uint32_t tick) {
    const uint32_t seconds = tick / ticks_per_second;
    std::string text = std::to_string(seconds / 60);
    if (text.size() < 2)
        text.insert(text.begin(), '0');
    text.push_back(':');
    text.push_back(static_cast<char>('0' + (seconds % 60) / 10));
    text.push_back(static_cast<char>('0' + seconds % 10));
    return text;
}

} // namespace

Picture picture_from_minimap(
    std::span<const uint8_t> minimap,
    uint32_t buffer_width,
    uint32_t buffer_height,
    int32_t map_pixel_width,
    int32_t map_pixel_height
) {
    Picture picture;
    if (buffer_width == 0 || buffer_height == 0 || map_pixel_width <= 0 || map_pixel_height <= 0 ||
        minimap.size() / buffer_width < buffer_height)
        return picture;
    const uint32_t edge = std::min(buffer_width, buffer_height);
    uint32_t width = edge;
    uint32_t height = edge;
    if (map_pixel_width >= map_pixel_height)
        height = static_cast<uint32_t>(int64_t{map_pixel_height} * edge / map_pixel_width);
    else
        width = static_cast<uint32_t>(int64_t{map_pixel_width} * edge / map_pixel_height);
    width = std::max<uint32_t>(width, 1);
    height = std::max<uint32_t>(height, 1);
    picture.width = width;
    picture.height = height;
    picture.pixels.resize(static_cast<std::size_t>(width) * height);
    for (uint32_t row = 0; row < height; ++row)
        std::memcpy(
            picture.pixels.data() + static_cast<std::size_t>(row) * width,
            minimap.data() + static_cast<std::size_t>(row) * buffer_width,
            width
        );
    return picture;
}

Picture
picture_from_tiles(const TileSource& tiles, int32_t map_pixel_width, int32_t map_pixel_height) {
    Picture picture;
    if (map_pixel_width <= 0 || map_pixel_height <= 0 || tiles.tiles_across == 0 ||
        tiles.tile_pixels.size() < tile_pixels_each)
        return picture;
    const uint32_t tiles_down = static_cast<uint32_t>(tiles.tile_map.size() / tiles.tiles_across);
    const auto map_width = static_cast<uint32_t>(map_pixel_width);
    const auto map_height = static_cast<uint32_t>(map_pixel_height);
    if ((map_width - 1) / tile_side >= tiles.tiles_across ||
        (map_height - 1) / tile_side >= tiles_down)
        return picture;
    uint32_t width = tile_picture_side;
    uint32_t height = tile_picture_side;
    if (map_width >= map_height)
        height = static_cast<uint32_t>(uint64_t{map_height} * tile_picture_side / map_width);
    else
        width = static_cast<uint32_t>(uint64_t{map_width} * tile_picture_side / map_height);
    width = std::max<uint32_t>(width, 1);
    height = std::max<uint32_t>(height, 1);
    const std::size_t tile_count = tiles.tile_pixels.size() / tile_pixels_each;
    picture.width = width;
    picture.height = height;
    picture.pixels.resize(static_cast<std::size_t>(width) * height);
    for (uint32_t row = 0; row < height; ++row) {
        const uint32_t map_y = static_cast<uint32_t>(uint64_t{row} * map_height / height);
        for (uint32_t column = 0; column < width; ++column) {
            const uint32_t map_x = static_cast<uint32_t>(uint64_t{column} * map_width / width);
            std::size_t tile =
                tiles.tile_map
                    [static_cast<std::size_t>(map_y / tile_side) * tiles.tiles_across +
                     map_x / tile_side];
            if (tile >= tile_count)
                tile = 0;
            picture.pixels[static_cast<std::size_t>(row) * width + column] =
                tiles.tile_pixels
                    [tile * tile_pixels_each + (map_y % tile_side) * tile_side + map_x % tile_side];
        }
    }
    return picture;
}

const char* mark_letter(Mark mark) noexcept {
    switch (mark) {
    case Mark::mobile:
        return "m";
    case Mark::aircraft:
        return "a";
    case Mark::building:
        return "b";
    case Mark::commander:
        return "c";
    }
    return "m";
}

Mark mark_of(const oa::World& world, const oa::Unit& unit) noexcept {
    const oa::UnitDef* def = oa::world_unit_def_of(&world, &unit);
    if (def == nullptr)
        return Mark::mobile;
    if ((def->abilities & OA_UNIT_DEF_ABILITY_COMMANDER) != 0)
        return Mark::commander;
    if (def->max_velocity == 0)
        return Mark::building;
    if ((def->flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0)
        return Mark::aircraft;
    return Mark::mobile;
}

std::array<int32_t, 2> minimap_place(const oa::Unit& unit) noexcept {
    return {whole(unit.position.x), whole(unit.position.z) - (whole(unit.position.y) >> 1)};
}

bool Movie::begin(const Start& start, const oa::World& world) {
    started_ = false;
    const Settings& settings = start.settings;
    const Picture& picture = start.picture;
    if (settings.speed_hundredths < min_speed_hundredths ||
        settings.speed_hundredths > max_speed_hundredths || settings.frames_per_second == 0 ||
        settings.frames_per_second > max_frames_per_second || settings.scale == 0 ||
        settings.scale > max_scale || picture.width == 0 || picture.height == 0 ||
        picture.pixels.size() != static_cast<std::size_t>(picture.width) * picture.height ||
        start.map_pixel_width <= 0 || start.map_pixel_height <= 0 ||
        start.palette_rgbx.size() < palette_entries * palette_entry_bytes)
        return false;
    const uint32_t scale = settings.scale;
    const uint32_t strip = scale * static_cast<uint32_t>(glyph_rows + 2 * strip_padding);
    if (picture.width > apng::max_side / scale || picture.height > (apng::max_side - strip) / scale)
        return false;
    settings_ = settings;
    picture_width_ = picture.width;
    picture_height_ = picture.height;
    width_ = picture.width * scale;
    strip_height_ = strip;
    height_ = picture.height * scale + strip;
    map_pixel_width_ = start.map_pixel_width;
    map_pixel_height_ = start.map_pixel_height;
    player_colours_ = start.player_colours;
    listed_ = start.listed;
    for (std::size_t index = 0; index < palette_entries; ++index) {
        const uint8_t* entry = start.palette_rgbx.data() + index * palette_entry_bytes;
        palette_[index] = {entry[0], entry[1], entry[2]};
    }
    white_ = nearest(palette_, wanted_white, palette_entries);
    yellow_ = nearest(palette_, wanted_yellow, palette_entries);
    orange_ = nearest(palette_, wanted_orange, palette_entries);
    red_ = nearest(palette_, wanted_red, palette_entries);
    dark_red_ = nearest(palette_, wanted_dark_red, palette_entries);
    black_ = nearest(palette_, wanted_black, palette_entries);
    strip_ = nearest(palette_, wanted_strip, palette_entries);
    text_ = nearest(palette_, wanted_text, palette_entries);

    // The background: the picture, each pixel a square of scale pixels,
    // over the strip.
    background_.assign(static_cast<std::size_t>(width_) * height_, strip_);
    for (uint32_t row = 0; row < picture.height * scale; ++row) {
        const uint8_t* source =
            picture.pixels.data() + static_cast<std::size_t>(row / scale) * picture.width;
        uint8_t* target = background_.data() + static_cast<std::size_t>(row) * width_;
        for (uint32_t column = 0; column < width_; ++column)
            target[column] = source[column / scale];
    }

    // The kept index is an entry no frame draws. When the map uses every
    // entry the others leave, its least used entry is drawn as the nearest
    // other colour, which frees it.
    std::array<uint32_t, palette_entries> uses{};
    for (const uint8_t pixel : background_)
        ++uses[pixel];
    std::array<bool, palette_entries> drawn{};
    for (const uint8_t colour : {white_, yellow_, orange_, red_, dark_red_, black_, strip_, text_})
        drawn[colour] = true;
    for (const uint8_t colour : player_colours_)
        drawn[colour] = true;
    std::size_t kept = palette_entries;
    for (std::size_t index = palette_entries; index-- > 0;) {
        if (!drawn[index] && uses[index] == 0) {
            kept = index;
            break;
        }
    }
    if (kept == palette_entries) {
        uint32_t fewest = std::numeric_limits<uint32_t>::max();
        for (std::size_t index = 0; index < palette_entries; ++index) {
            if (!drawn[index] && uses[index] < fewest) {
                fewest = uses[index];
                kept = index;
            }
        }
        if (kept == palette_entries)
            return false;
        const apng::Rgb& freed = palette_[kept];
        const uint8_t stand_in = nearest(palette_, {freed.r, freed.g, freed.b}, kept);
        for (uint8_t& pixel : background_)
            if (pixel == kept)
                pixel = stand_in;
    }
    kept_index_ = static_cast<uint8_t>(kept);

    if (settings.pictures) {
        apng::MovieHeader header;
        header.width = width_;
        header.height = height_;
        header.palette = palette_;
        header.kept_index = kept_index_;
        header.delay_units_per_second = static_cast<uint16_t>(settings.frames_per_second);
        header.plays = apng::plays_for_ever;
        if (!writer_.start(header)) {
            refusal_ = writer_.last_refusal();
            return false;
        }
    }
    flash_frames_ = std::max<uint32_t>(3, settings.frames_per_second * 2 / 5);
    cross_frames_ = settings.frames_per_second * 3;
    base_tick_ = world.game.tick;
    steps_ = 0;
    first_tick_ = world.game.tick;
    last_tick_ = world.game.tick;
    frames_taken_ = 0;
    any_frame_ = false;
    full_ = false;
    ended_ = false;
    refusal_ = apng::Refusal::none;
    deaths_.clear();
    track_.clear();
    canvas_.clear();

    std::string& line = track_;
    line.append("{\"kind\":\"header\",\"format\":1,\"map\":");
    append_json_string(line, start.map_name);
    line.append(",\"map-width\":");
    append_number(line, map_pixel_width_);
    line.append(",\"map-height\":");
    append_number(line, map_pixel_height_);
    line.append(",\"movie-width\":");
    append_number(line, width_);
    line.append(",\"movie-height\":");
    append_number(line, height_);
    line.append(",\"scale\":");
    append_number(line, scale);
    line.append(",\"speed\":");
    append_speed(line, settings.speed_hundredths);
    line.append(",\"frames-per-second\":");
    append_number(line, settings.frames_per_second);
    line.append(",\"start-tick\":");
    append_number(line, first_tick_);
    line.append(",\"seats\":[");
    bool first = true;
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        if (!listed_[player])
            continue;
        if (!first)
            line.push_back(',');
        first = false;
        line.append("{\"seat\":");
        append_number(line, int64_t{player} + 1);
        line.append(",\"colour\":");
        append_colour(line, palette_[player_colours_[player]]);
        line.push_back('}');
    }
    line.append("]}\n");
    started_ = true;
    return true;
}

void Movie::note_death(const oa::World& world, uint16_t unit) {
    if (!started_ || ended_ || unit >= world.unit_slot_count || world.units == nullptr)
        return;
    const oa::Unit& record = world.units[unit];
    Death death;
    death.tick = world.game.tick;
    death.unit = unit;
    death.player = record.owner_index;
    const std::array<int32_t, 2> place = minimap_place(record);
    death.x = place[0];
    death.y = place[1];
    death.mark = mark_of(world, record);
    const std::string_view name = type_name(world, record);
    std::memcpy(death.type, name.data(), std::min(name.size(), sizeof death.type - 1));
    deaths_.push_back(death);
}

uint32_t Movie::due_tick(uint64_t step) const noexcept {
    const uint64_t ticks = step * ticks_per_second * settings_.speed_hundredths /
                           (uint64_t{100} * settings_.frames_per_second);
    const uint64_t due = base_tick_ + ticks;
    return due > std::numeric_limits<uint32_t>::max() ? std::numeric_limits<uint32_t>::max()
                                                      : static_cast<uint32_t>(due);
}

void Movie::observe(const oa::World& world) {
    if (!started_ || ended_)
        return;
    const uint32_t tick = world.game.tick;
    // A jump back, or forward past two seconds of movie, is a cut: the next
    // frame is taken now and the schedule goes on from it.
    if (any_frame_ && tick < last_tick_) {
        base_tick_ = tick;
        steps_ = 0;
    }
    if (due_tick(steps_ + 2 * uint64_t{settings_.frames_per_second}) <= tick) {
        base_tick_ = tick;
        steps_ = 0;
    }
    while (due_tick(steps_) <= tick) {
        take_frame(world, due_tick(steps_));
        ++steps_;
        if (due_tick(steps_) == std::numeric_limits<uint32_t>::max())
            break;
    }
}

void Movie::end(const oa::World* world) {
    if (!started_ || ended_)
        return;
    if (world != nullptr) {
        if (!any_frame_ || world->game.tick != last_tick_)
            take_frame(*world, world->game.tick);
        // The last frames' flashes play out over the end of the match before
        // the hold.
        for (uint32_t extra = 0; extra < flash_frames_; ++extra) {
            const bool flashing =
                std::any_of(deaths_.begin(), deaths_.end(), [&](const Death& death) {
                    return death.shown && frames_taken_ - death.first_frame < flash_frames_;
                });
            if (!flashing)
                break;
            take_frame(*world, world->game.tick);
        }
    }
    if (settings_.pictures && writer_.frame_count() != 0)
        std::ignore = writer_.hold_last(
            static_cast<uint16_t>(end_hold_seconds * settings_.frames_per_second)
        );
    track_.append("{\"kind\":\"end\",\"tick\":");
    append_number(track_, last_tick_);
    track_.append(",\"frames\":");
    append_number(track_, frames_taken_);
    track_.append("}\n");
    ended_ = true;
}

bool Movie::write(std::vector<uint8_t>& file) {
    if (!started_ || !settings_.pictures || writer_.frame_count() == 0)
        return false;
    if (!writer_.finish(file)) {
        refusal_ = writer_.last_refusal();
        return false;
    }
    return true;
}

std::string Movie::take_track() {
    std::string taken;
    taken.swap(track_);
    return taken;
}

void Movie::take_frame(const oa::World& world, uint32_t due) {
    const uint32_t frame = frames_taken_;
    const uint32_t tick = world.game.tick;
    for (Death& death : deaths_) {
        if (death.shown || death.tick > due)
            continue;
        death.shown = true;
        death.first_frame = frame;
        track_.append("{\"kind\":\"death\",\"frame\":");
        append_number(track_, frame);
        track_.append(",\"tick\":");
        append_number(track_, death.tick);
        track_.append(",\"unit\":");
        append_number(track_, death.unit);
        track_.append(",\"seat\":");
        append_number(track_, int64_t{death.player} + 1);
        track_.append(",\"x\":");
        append_number(track_, death.x);
        track_.append(",\"y\":");
        append_number(track_, death.y);
        track_.append(",\"mark\":\"");
        track_.append(mark_letter(death.mark));
        track_.append("\",\"type\":");
        append_json_string(track_, death.type);
        track_.append("}\n");
    }
    if (settings_.pictures && !full_) {
        draw_frame(world, frame);
        if (!writer_.add_frame(canvas_, 1)) {
            refusal_ = writer_.last_refusal();
            full_ = true;
        } else if (writer_.stored_bytes() > max_stored_bytes) {
            full_ = true;
        }
    }
    write_frame_line(world, frame);
    // A death is dropped once its flash, and a building's cross, are over.
    std::erase_if(deaths_, [&](const Death& death) {
        if (!death.shown)
            return false;
        const uint32_t lasts =
            death.mark == Mark::building ? std::max(flash_frames_, cross_frames_) : flash_frames_;
        return frame + 1 - death.first_frame >= lasts;
    });
    ++frames_taken_;
    last_tick_ = tick;
    any_frame_ = true;
}

int32_t Movie::movie_x(int32_t world_x) const noexcept {
    return static_cast<int32_t>(
        int64_t{world_x} * (int64_t{picture_width_} * settings_.scale) / map_pixel_width_
    );
}

int32_t Movie::movie_y(int32_t world_y) const noexcept {
    return static_cast<int32_t>(
        int64_t{world_y} * (int64_t{picture_height_} * settings_.scale) / map_pixel_height_
    );
}

void Movie::fill_rect(
    int32_t x, int32_t y, int32_t width, int32_t height, uint8_t colour, bool strip
) {
    const int32_t top_limit = strip ? static_cast<int32_t>(height_ - strip_height_) : 0;
    const int32_t bottom_limit =
        strip ? static_cast<int32_t>(height_) : static_cast<int32_t>(height_ - strip_height_);
    const int32_t left = std::max(x, 0);
    const int32_t right = std::min(x + width, static_cast<int32_t>(width_));
    const int32_t top = std::max(y, top_limit);
    const int32_t bottom = std::min(y + height, bottom_limit);
    if (left >= right || top >= bottom)
        return;
    for (int32_t row = top; row < bottom; ++row)
        std::memset(
            canvas_.data() + static_cast<std::size_t>(row) * width_ + left,
            colour,
            static_cast<std::size_t>(right - left)
        );
}

void Movie::outline_rect(int32_t x, int32_t y, int32_t width, int32_t height, uint8_t colour) {
    fill_rect(x, y, width, 1, colour);
    fill_rect(x, y + height - 1, width, 1, colour);
    fill_rect(x, y, 1, height, colour);
    fill_rect(x + width - 1, y, 1, height, colour);
}

void Movie::ring(int32_t x, int32_t y, int32_t radius, int32_t thickness, uint8_t colour) {
    const int64_t outer = int64_t{radius} * radius;
    const int32_t inner_radius = radius - thickness;
    const int64_t inner = inner_radius > 0 ? int64_t{inner_radius} * inner_radius : -1;
    for (int32_t dy = -radius; dy <= radius; ++dy) {
        for (int32_t dx = -radius; dx <= radius; ++dx) {
            const int64_t distance = int64_t{dx} * dx + int64_t{dy} * dy;
            if (distance <= outer && distance > inner)
                fill_rect(x + dx, y + dy, 1, 1, colour);
        }
    }
}

void Movie::cross(int32_t x, int32_t y, int32_t half, uint8_t colour) {
    for (int32_t step = -half; step <= half; ++step) {
        fill_rect(x + step, y + step, 2, 1, colour);
        fill_rect(x + step, y - step, 2, 1, colour);
    }
}

int32_t Movie::draw_text(int32_t x, int32_t y, std::string_view text, uint8_t colour) {
    const auto cell = static_cast<int32_t>(settings_.scale);
    for (const char character : text) {
        for (const Glyph& glyph : glyphs) {
            if (glyph.character != character)
                continue;
            for (int32_t row = 0; row < glyph_rows; ++row)
                for (int32_t column = 0; column < glyph_columns; ++column)
                    if ((glyph.rows[static_cast<std::size_t>(row)] >>
                         (glyph_columns - 1 - column)) &
                        1)
                        fill_rect(x + column * cell, y + row * cell, cell, cell, colour, true);
            break;
        }
        x += glyph_advance * cell;
    }
    return x;
}

void Movie::draw_frame(const oa::World& world, uint32_t frame) {
    canvas_ = background_;
    const auto scale = static_cast<int32_t>(settings_.scale);

    // Crosses where buildings were lost, under the dots.
    for (const Death& death : deaths_) {
        if (!death.shown || death.mark != Mark::building ||
            frame - death.first_frame >= cross_frames_)
            continue;
        cross(movie_x(death.x), movie_y(death.y), 2 * scale + 1, dark_red_);
    }

    // Buildings first, then units that move, then commanders, so that what
    // moves shows over what stands.
    std::array<uint32_t, OA_PLAYER_COUNT> live{};
    for (const Mark pass : {Mark::building, Mark::mobile, Mark::commander}) {
        for (uint32_t slot = 1; slot < world.unit_slot_count && world.units != nullptr; ++slot) {
            const oa::Unit& unit = world.units[slot];
            if (unit.type_index == 0)
                continue;
            Mark mark = mark_of(world, unit);
            if (mark == Mark::aircraft)
                mark = Mark::mobile;
            if (mark != pass)
                continue;
            const uint8_t owner = unit.owner_index;
            if (owner < OA_PLAYER_COUNT)
                ++live[owner];
            const uint8_t colour =
                owner < OA_PLAYER_COUNT ? player_colours_[owner] : player_colours_[0];
            const std::array<int32_t, 2> place = minimap_place(unit);
            const int32_t x = movie_x(place[0]);
            const int32_t y = movie_y(place[1]);
            if (mark == Mark::building) {
                outline_rect(x - scale - 1, y - scale - 1, 2 * scale + 2, 2 * scale + 2, black_);
                fill_rect(x - scale, y - scale, 2 * scale, 2 * scale, colour);
            } else if (mark == Mark::commander) {
                // A light colour's commander is edged in black, any other in white.
                const oa::formats::apng::Rgb& fill = palette_[colour];
                const uint32_t light = 299u * fill.r + 587u * fill.g + 114u * fill.b;
                const uint8_t edge = light > light_colour_threshold ? black_ : white_;
                outline_rect(x - scale - 1, y - scale - 1, 2 * scale + 3, 2 * scale + 3, edge);
                fill_rect(x - scale, y - scale, 2 * scale + 1, 2 * scale + 1, colour);
            } else {
                fill_rect(x - scale / 2, y - scale / 2, scale + 1, scale + 1, colour);
            }
        }
    }

    // A flash where a unit died: a white disc, then rings that widen as they
    // turn yellow, orange and red. A building's and a commander's are half
    // as large again.
    for (const Death& death : deaths_) {
        if (!death.shown)
            continue;
        const uint32_t age = frame - death.first_frame;
        if (age >= flash_frames_)
            continue;
        const bool large = death.mark == Mark::building || death.mark == Mark::commander;
        const int32_t base = large ? 3 * scale : 2 * scale;
        const int32_t radius = base + static_cast<int32_t>(age) * scale;
        const int32_t x = movie_x(death.x);
        const int32_t y = movie_y(death.y);
        if (age == 0) {
            ring(x, y, radius, radius + 1, white_);
            continue;
        }
        const uint8_t colour = age == 1 ? yellow_ : age == 2 ? orange_ : red_;
        ring(x, y, radius, scale, colour);
    }

    // The strip: the match's clock and tick, then each player's colour and
    // live units, as many as fit.
    const int32_t text_top = static_cast<int32_t>(picture_height_) * scale + strip_padding * scale;
    int32_t x = strip_padding * scale;
    const uint32_t tick = world.game.tick;
    x = draw_text(x, text_top, clock_text(tick), text_);
    x = draw_text(x + glyph_advance * scale, text_top, "T" + std::to_string(tick), text_);
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        if (!listed_[player])
            continue;
        const std::string count = std::to_string(live[player]);
        const int32_t left = x + 2 * glyph_advance * scale;
        const int32_t needs = (swatch_columns + 1) * scale +
                              static_cast<int32_t>(count.size()) * glyph_advance * scale;
        if (left + needs > static_cast<int32_t>(width_))
            break;
        fill_rect(
            left,
            text_top,
            swatch_columns * scale,
            glyph_rows * scale,
            player_colours_[player],
            true
        );
        x = draw_text(left + (swatch_columns + 1) * scale, text_top, count, text_);
    }
}

void Movie::write_frame_line(const oa::World& world, uint32_t frame) {
    track_.append("{\"kind\":\"frame\",\"frame\":");
    append_number(track_, frame);
    track_.append(",\"tick\":");
    append_number(track_, world.game.tick);
    track_.append(",\"units\":[");
    bool first = true;
    for (uint32_t slot = 1; slot < world.unit_slot_count && world.units != nullptr; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index == 0)
            continue;
        if (!first)
            track_.push_back(',');
        first = false;
        const std::array<int32_t, 2> place = minimap_place(unit);
        track_.push_back('[');
        append_number(track_, slot);
        track_.push_back(',');
        append_number(track_, int64_t{unit.owner_index} + 1);
        track_.push_back(',');
        append_number(track_, place[0]);
        track_.push_back(',');
        append_number(track_, place[1]);
        track_.append(",\"");
        track_.append(mark_letter(mark_of(world, unit)));
        track_.append("\"]");
    }
    track_.append("]}\n");
}

} // namespace oa::present::minimap_movie
