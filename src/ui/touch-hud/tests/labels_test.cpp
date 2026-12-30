// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every touch button shows its whole word: the phone at 852x393 and the
// tablet at 1180x820, their sheets and the order ring, in English and in each
// language of the engine's own words, painted in the bundled fonts.
//
//   oa-ui-touch-hud-labels-test INTERFACE_TDF
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/paint/painter.hpp"
#include "oa/ui/touch_hud.hpp"
#include "oa/ui/touch_hud/touch_hud_paint.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace hud = oa::ui::touch_hud;
namespace languages = oa::data::languages;
namespace layout = oa::ui::display_layout;
namespace paint = oa::ui::paint;
namespace text_font = oa::platform::text_font;
using hud::Control;

/// A screen with touch controls on it.
struct Shown {
    const char* name{};       ///< what the test calls it
    hud::Viewport viewport{}; ///< the window
    hud::HudState state{};    ///< what the controls show
};

/// Returns the tones the test paints with: the words light on dark, each apart from the rest.
hud::Tones tones() {
    hud::Tones picked{};
    picked.panel = picked.sheet = picked.cell = {20, 20, 20, 255};
    picked.pressed = picked.edge = {60, 60, 60, 255};
    picked.lit = picked.lit_pressed = {150, 200, 60, 255};
    picked.ink = picked.on_accent = {0, 0, 0, 255};
    picked.label = picked.quiet = picked.danger_label = {240, 240, 240, 255};
    picked.danger = {200, 40, 40, 255};
    picked.danger_panel = {60, 10, 10, 255};
    return picked;
}

/// Returns a screen's pixels with its words given by a translation.
std::vector<uint8_t>
painted(const Shown& shown, text_font::FontStack& fonts, const hud::Translate& translate) {
    paint::Canvas canvas = paint::make_canvas(shown.viewport.width, shown.viewport.height);
    paint::Painter painter(canvas);
    const hud::Frame frame = hud::lay_out(shown.viewport, shown.state);
    const hud::PaintContext context{
        painter,
        &fonts,
        1.0F,
        1.0F,
        shown.viewport.px_per_point,
        translate,
        shown.state,
        frame,
        tones(),
        nullptr,
        nullptr,
        std::nullopt
    };
    hud::paint_controls(context);
    return {canvas.rgba.begin(), canvas.rgba.end()};
}

/// Returns the texts the words on a screen's buttons are translated by, each once.
std::vector<std::string> words_on(const Shown& shown) {
    std::vector<std::string> words;
    const auto add = [&](std::string_view word) {
        if (word.size() > 1 && std::find(words.begin(), words.end(), word) == words.end())
            words.emplace_back(word);
    };
    const hud::Frame frame = hud::lay_out(shown.viewport, shown.state);
    for (std::size_t at = 0; at < frame.control_count; ++at) {
        const auto& control = frame.controls[at];
        switch (control.control) {
        // These show an icon alone.
        case Control::zoom_in:
        case Control::zoom_out:
        case Control::banner_cancel:
        case Control::drawer_close:
        case Control::drawer_prev:
        case Control::drawer_next:
        case Control::group_chip:
            break;
        case Control::pause:
        case Control::menu:
        case Control::group_store:
            if (shown.viewport.device == hud::DeviceClass::tablet)
                add(hud::control_label_lookup(control.control, control.index, shown.state));
            break;
        default:
            add(hud::control_label_lookup(control.control, control.index, shown.state));
            break;
        }
    }
    return words;
}

/// Returns a word with its last letter made another, the widest there is, so that a button too
/// narrow for the word is too narrow for this one too.
std::string other_ending(std::string word) {
    while (word.size() > 1 && (static_cast<uint8_t>(word.back()) & 0xC0U) == 0x80U)
        word.pop_back();
    const bool wide = word.back() == 'W';
    word.back() = wide ? 'M' : 'W';
    return word;
}

/// Returns the screens the test paints.
std::vector<Shown> screens() {
    hud::Viewport phone{};
    phone.width = 852;
    phone.height = 393;
    phone.px_per_point = 1.0F;
    phone.device = hud::DeviceClass::phone;
    phone.chrome = layout::make_phone_layout(phone.width, phone.height, 1.0, phone.safe);
    hud::Viewport tablet{};
    tablet.width = 1180;
    tablet.height = 820;
    tablet.px_per_point = 1.0F;
    tablet.device = hud::DeviceClass::tablet;
    tablet.chrome = layout::make_match_layout(tablet.width, tablet.height);

    hud::HudState state{};
    state.in_match = true;
    state.has_selection = true;
    state.builder_selected = true;
    state.shared_game = true;
    const auto rail = [&state](const std::vector<hud::Order>& orders) {
        state.rail_count = static_cast<uint8_t>(orders.size() + 1U);
        for (std::size_t slot = 0; slot < orders.size(); ++slot) {
            state.rail[slot].order = orders[slot];
            state.rail[slot].available = true;
            state.rail[slot].more = false;
        }
        state.rail[orders.size()].more = true;
    };
    using hud::Order;
    std::vector<Shown> all;
    rail({Order::move, Order::attack, Order::patrol, Order::guard, Order::stop});
    all.push_back({"phone", phone, state});
    all.push_back({"tablet", tablet, state});
    for (const auto sheet : {hud::Sheet::select_menu, hud::Sheet::speed}) {
        state.sheet = sheet;
        all.push_back({"tablet menu", tablet, state});
    }
    for (const auto sheet :
         {hud::Sheet::select_menu, hud::Sheet::phone_menu, hud::Sheet::speed, hud::Sheet::more}) {
        state.sheet = sheet;
        all.push_back({"phone sheet", phone, state});
    }
    state.sheet = hud::Sheet::none;
    state.builder_selected = false;
    rail({Order::reclaim, Order::repair, Order::capture, Order::blast});
    state.placement.active = true;
    all.push_back({"phone placing", phone, state});
    state.placement.active = false;
    rail({Order::load, Order::unload, Order::repair});
    all.push_back({"phone transport", phone, state});
    return all;
}

/// Checks that a screen's buttons show their words whole in a language: another last letter
/// shows, which it does not on a button that cuts the word.
void buttons_show_whole_words(
    const Shown& shown,
    text_font::FontStack& fonts,
    const languages::InterfaceText& catalogue,
    const languages::Language& language
) {
    const hud::Translate translate = [&](std::string_view text) {
        return std::string(catalogue.text(text, language));
    };
    const auto whole = painted(shown, fonts, translate);
    for (const auto& word : words_on(shown)) {
        const hud::Translate changed = [&](std::string_view text) {
            return text == word ? other_ending(translate(text)) : translate(text);
        };
        const bool shows = painted(shown, fonts, changed) != whole;
        if (!shows)
            std::printf(
                "labels: %s, %.*s: \"%s\" is cut\n",
                shown.name,
                static_cast<int>(language.tag.size()),
                language.tag.data(),
                translate(word).c_str()
            );
        OA_CHECK(shows);
    }
}

} // namespace

int main(int argc, char** argv) {
    const auto olive = hud::tones_of(oa::ui::kit::olive_tones);
    const auto parchment = hud::tones_of(oa::ui::kit::parchment_tones);
    const auto grey = hud::tones_of(oa::ui::kit::grey_tones);
    OA_CHECK((olive.ink == paint::Rgba{0x1b, 0x1e, 0x19, 255}));
    OA_CHECK((olive.panel == paint::Rgba{0x1b, 0x1e, 0x19, 217}));
    OA_CHECK((parchment.ink == paint::Rgba{0xf9, 0xf7, 0xdf, 255}));
    OA_CHECK((parchment.panel == paint::Rgba{0x54, 0x4c, 0x36, 217}));
    OA_CHECK((grey.ink == paint::Rgba{0x19, 0x19, 0x19, 255}));

    if (argc != 2) {
        std::fprintf(stderr, "usage: oa-ui-touch-hud-labels-test INTERFACE_TDF\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    languages::InterfaceText catalogue;
    std::string error;
    const bool read = !bytes.empty() && catalogue.add(bytes, &error);
    if (!read)
        std::fprintf(stderr, "%s: %s\n", argv[1], error.c_str());
    OA_CHECK(read);
    const std::unique_ptr<text_font::FontStack> fonts =
        text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(fonts != nullptr);
    if (!read || fonts == nullptr)
        return oa::test::check_exit_status();
    const auto all = screens();
    for (const std::string_view tag : {"en", "de", "fr", "es", "it"}) {
        const auto* language = languages::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language == nullptr)
            continue;
        for (const auto& shown : all)
            buttons_show_whole_words(shown, *fonts, catalogue, *language);
    }
    return oa::test::check_exit_status();
}
