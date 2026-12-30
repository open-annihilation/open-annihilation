// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Captions over the player's own pictures: the shown language's
// pictures.tdf captions (Runtime::language_pictures) drawn in the bundled
// fonts and the language packs' faces over the GAF sequences and bitmaps it
// names as they are loaded (oa/present/picture_captions.hpp).

#include "oa/app/runtime.hpp"

#include "factory_button_art.hpp"

#include "oa/platform/text_font.hpp"
#include "oa/present/picture_captions/caption_pictures.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

namespace {

namespace text_font = oa::platform::text_font;

/// The palette the game's GAF pictures are drawn in.
constexpr std::string_view game_palette_file = "palettes/PALETTE.PAL";
/// The game's font in the lettering of its order buttons.
constexpr std::string_view button_font_name = "HATT12";
/// Bytes of a palette: 256 entries of red, green, blue and one unused.
constexpr std::size_t palette_bytes = 1024;
/// Bytes of one palette entry.
constexpr std::size_t palette_entry_bytes = 4;
/// Bytes of one RGB pixel.
constexpr std::size_t rgb_pixel_bytes = 3;

/// Tells whether a picture's path lies in one of the game data's folders
/// for a language, whose name joins a folder and the language's word with
/// '-' (bitmaps-German, anims-Chinese).
bool in_language_folder(std::string_view path, std::string_view word) {
    const auto slash = path.find_last_of("/\\");
    if (slash == std::string_view::npos || word.empty())
        return false;
    const std::string_view folder = path.substr(0, slash);
    const auto dash = folder.find_last_of('-');
    if (dash == std::string_view::npos || folder.size() - dash - 1 != word.size())
        return false;
    for (std::size_t index = 0; index < word.size(); ++index) {
        const auto lower = [](char letter) {
            return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
        };
        if (lower(folder[dash + 1 + index]) != lower(word[index]))
            return false;
    }
    return true;
}

/// Reads the game palette once.
///
/// @param assets the game's files
/// @param[in,out] state what keeps it
/// @return true when it is held
template <class State>
bool read_caption_palette(oa::AssetStore& assets, State& state) {
    if (!state.palette_read) {
        state.palette_read = true;
        try {
            state.palette = assets.read(std::string(game_palette_file)).bytes;
        } catch (const std::exception&) {
            state.palette.clear();
        }
    }
    return state.palette.size() == palette_bytes;
}

} // namespace

struct Runtime::PictureCaptionState {
    /// Guards the fonts and the palette, which one thread at a time uses.
    std::mutex mutex{};
    /// The fonts the captions are drawn in, with the language shown's pack faces.
    oa::present::CaptionFonts fonts{};
    /// The game palette has been read, or failed to.
    bool palette_read{};
    /// The game palette; empty when it cannot be read.
    std::vector<uint8_t> palette{};
};

void Runtime::destroy_picture_caption_state(PictureCaptionState* state) noexcept {
    delete state;
}

oa::present::CaptionDraw Runtime::caption_pen(PictureCaptionState& state) const {
    const auto follow = [this](text_font::FontStack* stack, std::optional<uint64_t>& generation) {
        return follow_language_fonts(stack, generation);
    };
    return state.fonts.open(follow) ? state.fonts.pen() : oa::present::CaptionDraw{};
}

void Runtime::caption_gaf_pictures(
    std::string_view file, oa::formats::gaf::Archive& archive, std::size_t first_sequence
) {
    if (in_language_folder(file, shown_language().game_name))
        return;
    const auto& captions = language_pictures();
    if (captions.all().empty())
        return;
    if (!picture_caption_state_)
        picture_caption_state_.reset(new PictureCaptionState{});
    auto& state = *picture_caption_state_;
    const std::lock_guard lock(state.mutex);
    if (!read_caption_palette(assets_, state))
        return;
    oa::present::caption_sequences(
        file,
        archive,
        first_sequence,
        state.palette,
        [&captions](const std::string& name) { return captions.find(name); },
        [&] { return caption_pen(state); }
    );
}

void Runtime::caption_bitmap(std::string_view file, oa::Image& image) {
    if (in_language_folder(file, shown_language().game_name))
        return;
    const auto& captions = language_pictures();
    if (captions.all().empty())
        return;
    if (!picture_caption_state_)
        picture_caption_state_.reset(new PictureCaptionState{});
    const auto* keys = captions.find(oa::present::picture_name(file));
    const std::size_t pixel_count = static_cast<std::size_t>(image.width) * image.height;
    if (keys == nullptr || !image.palette || image.indices.size() != pixel_count ||
        image.rgb.size() != pixel_count * rgb_pixel_bytes)
        return;
    auto& state = *picture_caption_state_;
    const std::lock_guard lock(state.mutex);
    const auto draw = caption_pen(state);
    if (!draw)
        return;
    std::array<oa::present::IndexedPicture, 1> frames{oa::present::IndexedPicture{
        static_cast<int32_t>(image.width), static_cast<int32_t>(image.height), image.indices
    }};
    const auto entry = oa::present::read_picture_caption(*keys);
    if (oa::present::caption_frames(frames, *image.palette, entry, draw) == 0)
        return;
    // The RGB plane shows the indices again through the bitmap's palette.
    const auto& palette = *image.palette;
    for (std::size_t pixel = 0; pixel < pixel_count; ++pixel) {
        const std::size_t entry_at =
            static_cast<std::size_t>(image.indices[pixel]) * palette_entry_bytes;
        std::memcpy(&image.rgb[pixel * rgb_pixel_bytes], &palette[entry_at], rgb_pixel_bytes);
    }
}

std::optional<oa::formats::gaf::Sequence> Runtime::caption_factory_button(
    const std::string& name,
    const oa::formats::gaf::Sequence& cloak,
    uint16_t width,
    std::string_view word
) {
    if (!picture_caption_state_)
        picture_caption_state_.reset(new PictureCaptionState{});
    auto& state = *picture_caption_state_;
    const std::lock_guard lock(state.mutex);
    if (!read_caption_palette(assets_, state))
        return std::nullopt;
    const auto game_font = oa::formats::fnt::load_named_fnt(assets_, button_font_name, {});
    const auto game_line = game_font.ok() ? button_line(*game_font.value, word) : std::nullopt;
    const auto pack_pen = caption_pen(state);
    const auto draw = [&](std::string_view text, int32_t pixel_size) {
        // The game's font has one size. A word too wide in it takes the
        // pack's fonts, which shrink.
        if (game_line && (game_line->width <= width * 3 / 4 || !pack_pen))
            return game_line;
        return pack_pen ? pack_pen(text, pixel_size) : std::nullopt;
    };
    return make_factory_button(name, cloak, state.palette, width, word, draw);
}

std::vector<std::string> Runtime::picture_captions_missing_glyphs() {
    if (!picture_caption_state_)
        picture_caption_state_.reset(new PictureCaptionState{});
    auto& state = *picture_caption_state_;
    const std::lock_guard lock(state.mutex);
    std::vector<std::string> missing;
    for (const auto& [picture, keys] : language_pictures().all())
        for (const std::string& text : oa::present::read_picture_caption(keys).texts)
            if (!text.empty() && !state.fonts.draws(text))
                missing.push_back(picture + ": " + text);
    return missing;
}

} // namespace oa::app
