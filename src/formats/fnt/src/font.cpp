// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/tdf.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace oa::formats::fnt {
namespace {
constexpr std::size_t fnt_header_bytes = file_header_bytes;
constexpr std::size_t fnt_data_start = file_preamble_bytes;

struct FileHeader {
    uint16_t height = 0;
    uint16_t word_after_height = 0; // low byte: rows every glyph starts above the pen
    std::array<uint16_t, limit::glyph_count> offsets{};
};

constexpr uint8_t first_printable = 0x20;
constexpr uint8_t height_reference = 0x49;

using base::bytes::ByteReader;
using base::bytes::DecodeCode;
using base::bytes::DecodeError;
using base::bytes::Decoded;
} // namespace

Decoded<Font> parse_fnt(std::span<const uint8_t> b) {
    if (b.size() > limit::input_bytes)
        return DecodeError{
            DecodeCode::limit_exceeded,
            limit::input_bytes,
            "FNT font exceeds the 4 MiB safety limit"
        };
    if (b.size() < fnt_data_start)
        return DecodeError{
            DecodeCode::truncated, b.size(), "FNT is shorter than its 516-byte header"
        };
    ByteReader reader(b);
    FileHeader disk;
    disk.height = reader.u16();
    disk.word_after_height = reader.u16();
    for (auto& offset : disk.offsets)
        offset = reader.u16();
    Font out;
    out.nominal_height = disk.height;
    out.word_after_height = disk.word_after_height;
    if (out.nominal_height == 0 || out.nominal_height > limit::glyph_height)
        return DecodeError{DecodeCode::out_of_range, 0, "FNT glyph height is outside 1..128"};
    for (std::size_t c = 0; c < limit::glyph_count; ++c) {
        const std::size_t offset = disk.offsets[c];
        if (offset == 0)
            continue;
        const auto offset_at = fnt_header_bytes + c * sizeof(uint16_t);
        if (offset < fnt_data_start || offset >= b.size())
            return DecodeError{
                DecodeCode::out_of_range, offset_at, "FNT glyph offset lies outside glyph data"
            };
        const auto width = b[offset];
        if (width == 0 || width > limit::glyph_width)
            return DecodeError{
                DecodeCode::out_of_range, offset, "FNT glyph width is outside 1..128"
            };
        const std::size_t count = static_cast<std::size_t>(width) * out.nominal_height;
        const std::size_t packed = (count + 7U) / 8U;
        const auto bitmap = reader.bytes_at(offset + 1, packed);
        if (!reader.ok())
            return DecodeError{DecodeCode::truncated, offset + 1, "truncated FNT glyph bitmap"};
        Glyph glyph;
        glyph.width = width;
        glyph.height = out.nominal_height;
        // FNT is a monochrome mask. Index 255 is the explicit palette-raster
        // foreground; callers can remap it to the current GUI palette.
        glyph.pixels.assign(count, foreground_index);
        glyph.coverage.resize(count);
        for (std::size_t bit = 0; bit < count; ++bit)
            glyph.coverage[bit] = static_cast<uint8_t>((bitmap[bit / 8U] >> (7U - bit % 8U)) & 1U);
        out.glyphs[c] = std::move(glyph);
    }
    return out;
}

Decoded<Font> parse_gaf(std::span<const uint8_t> b, uint16_t side_limit, formats::gaf::Game game) {
    if (b.size() > limit::input_bytes)
        return DecodeError{
            DecodeCode::limit_exceeded,
            limit::input_bytes,
            "GAF font exceeds the 4 MiB safety limit"
        };
    // A glyph's size is refused before any of its pixels are decoded.
    const auto parsed = formats::gaf::parse(b, formats::gaf::PixelData::decoded, side_limit, game);
    if (!parsed.ok() && parsed.error && parsed.error->code == formats::gaf::ErrorCode::side_limit)
        return DecodeError{
            DecodeCode::out_of_range,
            parsed.error->offset,
            "GAF font glyph dimensions exceed the font's side limit"
        };
    if (!parsed.ok())
        return DecodeError{
            DecodeCode::malformed,
            parsed.error ? parsed.error->offset : 0,
            "cannot parse GAF font",
            parsed.error ? static_cast<uint16_t>(parsed.error->code) : uint16_t{}
        };
    if (parsed.archive->sequences.empty())
        return DecodeError{DecodeCode::malformed, 0, "GAF font contains no sequence"};
    const auto& frames = parsed.archive->sequences.front().frames;
    if (frames.size() > limit::glyph_count)
        return DecodeError{
            DecodeCode::limit_exceeded, 0, "GAF font has more than 256 glyph frames"
        };
    Font out;
    out.gaf_backed = true;
    for (std::size_t c = 0; c < frames.size(); ++c) {
        const auto rendered = formats::gaf::render_normal(frames[c]);
        if (!rendered.ok())
            return DecodeError{
                DecodeCode::malformed,
                rendered.error ? rendered.error->offset : 0,
                "cannot render a GAF font glyph",
                static_cast<uint16_t>(c)
            };
        const auto& f = *rendered.frame;
        if (f.width > side_limit || f.height > side_limit)
            return DecodeError{
                DecodeCode::out_of_range,
                0,
                "GAF font glyph dimensions exceed the font's side limit",
                static_cast<uint16_t>(c)
            };
        out.glyphs[c] = Glyph{f.width, f.height, f.origin_x, f.origin_y, f.pixels, f.coverage};
        out.transparency_indices[c] = f.transparency_index;
    }
    if (out.glyphs[height_reference]) {
        out.nominal_height = out.glyphs[height_reference]->height;
        // The game normalizes every GUI-font frame after loading: it reads
        // frame 0x49's height, then subtracts that height from each frame's
        // signed origin_y field. Raw hattfont12 has origin_y=11,height=12;
        // the active GUI font therefore draws with origin_y=-1, placing its
        // bitmap one pixel below the centred pen coordinate the GUI passes.
        for (auto& glyph : out.glyphs) {
            if (!glyph)
                continue;
            const auto wrapped =
                static_cast<uint16_t>(static_cast<int32_t>(glyph->origin_y) - out.nominal_height);
            glyph->origin_y = std::bit_cast<int16_t>(wrapped);
        }
    }
    return out;
}

Decoded<Font> load_fnt(AssetStore& a, std::string_view p) {
    return parse_fnt(a.read(p).bytes);
}

Decoded<Font> load_gaf(AssetStore& a, std::string_view p) {
    return parse_gaf(a.read(p).bytes);
}

namespace {
enum class PairCase : uint8_t { upper_lower, lower_upper, lower_lower, upper_upper };

uint16_t pair_key(unsigned char first, unsigned char second) noexcept {
    return static_cast<uint16_t>((static_cast<uint16_t>(first) << 8U) | second);
}

/// Folds one ASCII letter the way a pair section stores it.
unsigned char fold_letter(unsigned char character, bool upper) noexcept {
    if (upper) {
        if (character >= 'a' && character <= 'z')
            return static_cast<unsigned char>(character - 'a' + 'A');
        return character;
    }
    if (character >= 'A' && character <= 'Z')
        return static_cast<unsigned char>(character - 'A' + 'a');
    return character;
}

void take_pairs(const formats::tdf::Block* section, PairCase cases, KerningTable& table) {
    const bool first_upper = cases == PairCase::upper_lower || cases == PairCase::upper_upper;
    const bool second_upper = cases == PairCase::lower_upper || cases == PairCase::upper_upper;
    std::vector<const formats::tdf::Property*> fields;
    fields.reserve(section->property_count);
    for (uint32_t index = 0; index < section->property_count; ++index)
        fields.push_back(&section->properties[index]);
    std::sort(fields.begin(), fields.end(), [](const auto* left, const auto* right) {
        return left->order < right->order;
    });
    for (const auto* field : fields) {
        const auto* key = field->key;
        if (key == nullptr || key[0] == '\0')
            continue;
        const auto first = fold_letter(static_cast<unsigned char>(key[0]), first_upper);
        const auto second = key[1] == '\0'
                                ? static_cast<unsigned char>(0)
                                : fold_letter(static_cast<unsigned char>(key[1]), second_upper);
        table.pairs[pair_key(first, second)] = formats::tdf::parse_int(field->value);
    }
}

std::optional<PairCase> pair_case_of(const char* name) noexcept {
    if (formats::tdf::compare_nocase(name, "Uppercase Lowercase Pairs") == 0)
        return PairCase::upper_lower;
    if (formats::tdf::compare_nocase(name, "Lowercase Uppercase Pairs") == 0)
        return PairCase::lower_upper;
    if (formats::tdf::compare_nocase(name, "Lowercase Lowercase Pairs") == 0)
        return PairCase::lower_lower;
    if (formats::tdf::compare_nocase(name, "Uppercase Uppercase Pairs") == 0)
        return PairCase::upper_upper;
    return std::nullopt;
}

std::string with_extension(std::string_view path, std::string_view extension) {
    const auto slash = path.find_last_of("/\\");
    const auto dot = path.find_last_of('.');
    std::string out;
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash))
        out.assign(path);
    else
        out.assign(path.substr(0, dot));
    out.push_back('.');
    out.append(extension);
    return out;
}

std::optional<formats::palette_sets::Palette> palette_of(std::span<const uint8_t> bytes) {
    if (bytes.size() == formats::palette_sets::palette_bytes) {
        formats::palette_sets::Palette palette{};
        std::copy(bytes.begin(), bytes.end(), palette.begin());
        return palette;
    }
    const auto picture = formats::palette_sets::palette_from_picture(bytes);
    if (picture.ok())
        return *picture.value;
    return std::nullopt;
}
} // namespace

Decoded<KerningTable> parse_kerning_table(std::string_view text) {
    formats::tdf::OwnedDocument document;
    formats::tdf::ParseError failure;
    if (!document.parse(text, &failure))
        return DecodeError{
            DecodeCode::malformed,
            failure.offset,
            formats::tdf::parse_status_message(failure.status),
            static_cast<uint16_t>(failure.status)
        };
    KerningTable table;
    const auto* section = formats::tdf::find_child(document.root(), "Kerning Table");
    if (section == nullptr)
        return table;
    table.present = true;
    table.tracking = formats::tdf::get_int(section, "Tracking", 0);
    table.numeral_tracking = formats::tdf::get_int(section, "NumeralTracking", 0);
    const auto children = formats::tdf::child_count(section);
    for (uint32_t index = 0; index < children; ++index) {
        const auto* child = formats::tdf::child_at(section, index);
        if (child == nullptr || child->name == nullptr)
            continue;
        const auto cases = pair_case_of(child->name);
        if (cases)
            take_pairs(child, *cases, table);
    }
    return table;
}

Decoded<Font> load_text_font(const AssetStore& assets, std::string_view resource) {
    auto font = parse_gaf(
        assets.read(resource).bytes, limit::text_glyph_side, formats::gaf::Game::kingdoms
    );
    if (!font.ok())
        return font;
    const auto table_path = with_extension(resource, "tdf");
    if (const auto table = assets.read_if_present(table_path)) {
        auto kerning = parse_kerning_table(
            std::string_view(
                reinterpret_cast<const char*>(table->bytes.data()), table->bytes.size()
            )
        );
        if (!kerning.ok())
            return kerning.error;
        font.value->kerning = std::move(*kerning.value);
    }
    font.value->palette = picture_palette(assets, resource);
    return font;
}

std::optional<palette_sets::Palette>
picture_palette(const AssetStore& assets, std::string_view resource) {
    std::optional<palette_sets::Palette> colours;
    if (const auto picture = assets.read_if_present(with_extension(resource, "pcx")))
        colours = palette_of(picture->bytes);
    if (!colours) {
        if (const auto palette = assets.read_if_present(with_extension(resource, "pal")))
            colours = palette_of(palette->bytes);
    }
    if (!colours) {
        if (const auto fallback = assets.read_if_present("palettes/guipal.pal"))
            colours = palette_of(fallback->bytes);
    }
    return colours;
}

int32_t
kerning_adjustment(const KerningTable& table, unsigned char first, unsigned char second) noexcept {
    const auto key = static_cast<uint16_t>((static_cast<uint16_t>(first) << 8U) | second);
    const auto found = table.pairs.find(key);
    if (found == table.pairs.end())
        return 0;
    return found->second;
}

int32_t layout_width(const Font& font, std::string_view text) noexcept {
    int32_t width = 0;
    for (std::size_t index = 0; index < text.size(); ++index) {
        const auto character = static_cast<unsigned char>(text[index]);
        if (character == 0)
            break;
        if (const auto& glyph = font.glyphs[character]) {
            int32_t origin = glyph->origin_x;
            if (origin < 0)
                origin = -origin;
            width += static_cast<int32_t>(glyph->width) + origin;
            if (font.kerning.present) {
                const auto tracking = character >= '0' && character <= '9'
                                          ? font.kerning.numeral_tracking
                                          : font.kerning.tracking;
                width += tracking;
            }
        }
        if (!font.kerning.present || index + 1 >= text.size())
            continue;
        const auto next = static_cast<unsigned char>(text[index + 1]);
        if (next == 0)
            continue;
        width += kerning_adjustment(font.kerning, character, next);
    }
    return width;
}

namespace {
constexpr std::string_view disk_font_extension = "FNT";
// Longest font path the game accepts, in bytes with the terminator.
constexpr std::size_t disk_font_path_bytes = 0x100;

/// Builds directory\name with its last dotted suffix replaced by ".FNT".
///
/// @return the path, or nullopt when it would not fit the font path limit
std::optional<std::string> disk_font_path(std::string_view directory, std::string_view name) {
    std::string path;
    path.reserve(directory.size() + name.size() + disk_font_extension.size() + 2);
    path.append(directory);
    path.push_back('\\');
    path.append(name);
    // The suffix dropped starts at the path's last dot, wherever it is. A dot
    // in the language directory counts: "fonts-en.gb\\smlfont" becomes
    // "fonts-en.FNT".
    if (const auto dot = path.rfind('.'); dot != std::string::npos)
        path.resize(dot);
    path.push_back('.');
    path.append(disk_font_extension);
    if (path.size() >= disk_font_path_bytes)
        return std::nullopt;
    return path;
}

struct LocatedFont {
    bool found = false;
    std::vector<uint8_t> bytes;
};

LocatedFont read_opened_font(AssetStore& assets, const std::string& path) {
    // The game treats a failed open as "absent". Other failures stay fatal.
    auto data = assets.read_if_present(path);
    if (!data)
        return {};
    return {true, std::move(data->bytes)};
}

Decoded<Font> font_from_opened_file(const LocatedFont& located) {
    // An empty or missing font file is fatal; no other path is tried.
    if (!located.found || located.bytes.empty())
        return DecodeError{DecodeCode::not_found, 0, "missing font file"};
    return parse_fnt(located.bytes);
}

const DecodeError font_path_too_long{
    DecodeCode::limit_exceeded, 0, "font path exceeds the 256-byte font path limit"
};
} // namespace

Decoded<Font> load_named_fnt(AssetStore& assets, std::string_view name, std::string_view language) {
    // The language comes from the game's language setting. The alternate path
    // is fonts-<language>\<name>, kept only when it opens.
    if (!language.empty()) {
        const auto alternate = disk_font_path(std::string("fonts-") + std::string(language), name);
        if (!alternate)
            return font_path_too_long;
        const auto located = read_opened_font(assets, *alternate);
        if (located.found)
            return font_from_opened_file(located);
    }
    const auto fallback = disk_font_path("fonts", name);
    if (!fallback)
        return font_path_too_long;
    return font_from_opened_file(read_opened_font(assets, *fallback));
}

uint32_t measure_text(const Font& f, std::string_view text) noexcept {
    uint32_t width = 0;
    for (const unsigned char c : text) {
        if (c < first_printable || !f.glyphs[c])
            continue;
        const auto add = f.glyphs[c]->width;
        width = add > std::numeric_limits<uint32_t>::max() - width
                    ? std::numeric_limits<uint32_t>::max()
                    : width + add;
    }
    return width;
}

std::string_view fit_text(const Font& f, std::string_view text, uint32_t width) noexcept {
    // Glyph widths are never negative, so the first character that would
    // take the width past `width` ends the longest start that fits.
    uint32_t used = 0;
    std::size_t kept = 0;
    for (const unsigned char c : text) {
        const uint32_t add = c < first_printable || !f.glyphs[c] ? 0U : f.glyphs[c]->width;
        if (add > width - used)
            break;
        used += add;
        ++kept;
    }
    return text.substr(0, kept);
}

uint16_t line_height(const Font& f) noexcept {
    const auto& g = f.glyphs[height_reference];
    const auto height = g ? g->height : f.nominal_height;
    return static_cast<uint16_t>(height + 2U);
}

int32_t row_lift(const Font& f) noexcept {
    return static_cast<int8_t>(static_cast<uint8_t>(f.word_after_height & 0xffU));
}

int32_t
raster_text(IndexedSurface dst, const Font& f, std::string_view text, int32_t x, int32_t y) {
    if (dst.stride < dst.width || (dst.height != 0 && dst.stride > dst.pixels.size() / dst.height))
        throw std::runtime_error("indexed destination has inconsistent bounds");
    if (!dst.coverage.empty() && (dst.height != 0 && dst.stride > dst.coverage.size() / dst.height))
        throw std::runtime_error("indexed destination coverage has inconsistent bounds");
    const int64_t lift = row_lift(f);
    for (const unsigned char c : text) {
        if (c < first_printable || !f.glyphs[c])
            continue;
        const auto& g = *f.glyphs[c];
        const auto count = static_cast<std::size_t>(g.width) * g.height;
        if (g.pixels.size() != count || g.coverage.size() != count)
            throw std::runtime_error("font glyph has inconsistent buffers");
        if (c != first_printable) {
            const auto left = static_cast<int64_t>(x) - g.origin_x;
            const auto top = static_cast<int64_t>(y) - g.origin_y - lift;
            for (uint32_t row = 0; row < g.height; ++row)
                for (uint32_t col = 0; col < g.width; ++col) {
                    const auto source = static_cast<std::size_t>(row) * g.width + col;
                    const auto dx = left + col;
                    const auto dy = top + row;
                    if (!g.coverage[source] || dx < 0 || dy < 0 ||
                        dx >= static_cast<int32_t>(dst.width) ||
                        dy >= static_cast<int32_t>(dst.height))
                        continue;
                    const auto target =
                        static_cast<std::size_t>(dy) * dst.stride + static_cast<std::size_t>(dx);
                    dst.pixels[target] = g.pixels[source];
                    if (!dst.coverage.empty())
                        dst.coverage[target] = 1;
                }
        }
        const auto next = static_cast<int64_t>(x) + g.width;
        x = static_cast<int32_t>(std::clamp<int64_t>(
            next, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max()
        ));
    }
    return x;
}
} // namespace oa::formats::fnt
