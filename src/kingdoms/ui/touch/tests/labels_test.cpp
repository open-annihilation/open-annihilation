// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every button of Kingdoms' tablet, phone and pad screens and every order of
// the ring shows its whole word, in English and in each language of the
// engine's own words. A letter added to a
// word shows on a button that has the whole word, and not on one that cuts it.
//
//   oa-kingdoms-ui-touch-labels-test INTERFACE_TDF
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace hud = oa::ui::touch_hud;
namespace languages = oa::data::languages;
namespace touch = oa::kingdoms::ui::touch;

/// What the overlay shows open.
enum class Open : uint8_t {
    nothing,
    sheet, ///< SPEED's, or MENU's on a phone
    ring,  ///< the order ring a held finger opens
};

/// A battle's frame and the player's hands on it.
struct Window {
    const char* name{};
    int width{};
    int height{};
    bool finger{}; ///< a finger touched it
    bool pad{};    ///< a pad was used: alone its own screen shows, else the buttons carry badges
    bool phone{};  ///< the window is a phone's; its frame is larger
    Open open{};
};

constexpr Window windows[] = {
    {"tablet", 640, 480, true, false},
    {"tablet with a pad", 640, 480, true, true},
    {"tablet at 1180x820", 1180, 820, true, false},
    {"tablet's speed", 640, 480, true, false, false, Open::sheet},
    {"tablet's ring", 640, 480, true, false, false, Open::ring},
    {"phone", 1040, 480, true, false, true},
    {"phone with a pad", 1040, 480, true, true, true},
    {"phone at 640x360", 853, 480, true, false, true},
    {"phone's menu", 1040, 480, true, false, true, Open::sheet},
    {"phone's ring", 1040, 480, true, false, true, Open::ring},
    {"pad", 640, 480, false, true},
    {"pad at 1280x800", 1280, 800, false, true},
};

/// Returns the battle frame with the overlay painted on it.
std::vector<uint16_t> painted(const touch::Overlay& overlay, const Window& window) {
    std::vector<uint16_t> frame(
        static_cast<std::size_t>(window.width) * static_cast<std::size_t>(window.height)
    );
    touch::paint_frame(
        overlay, frame.data(), window.width, window.height, window.width, nullptr, 0
    );
    return frame;
}

/// Tells whether two frames differ inside a button.
bool differs(
    const std::vector<uint16_t>& one,
    const std::vector<uint16_t>& other,
    int width,
    const hud::Rect& at
) {
    for (int y = at.y; y < at.y + at.height; ++y)
        for (int x = at.x; x < at.x + at.width; ++x) {
            const auto pixel = static_cast<std::size_t>(y * width + x);
            if (one[pixel] != other[pixel])
                return true;
        }
    return false;
}

/// A word a screen shows, and where.
struct Word {
    std::string lookup{}; ///< the text it is translated by
    std::string plain{};  ///< what shows where that has no translation
    hud::Rect at{};
};

/// Returns the words a screen's buttons and its order ring show.
std::vector<Word> words_on(const touch::Overlay& overlay) {
    std::vector<Word> words;
    const auto add = [&](hud::Control control, uint8_t index, const hud::Rect& at) {
        words.push_back(
            {std::string(hud::control_label_lookup(control, index, overlay.hud)),
             std::string(hud::control_label(control, index, overlay.hud)),
             at}
        );
    };
    for (std::size_t at = 0; at < overlay.frame.control_count; ++at) {
        const auto& control = overlay.frame.controls[at];
        switch (control.control) {
        // PAUSE and MENU may show their icon alone, and a group chip shows a number.
        case hud::Control::pause:
        case hud::Control::menu:
        case hud::Control::group_chip:
        // The ring's words are added below.
        case hud::Control::radial_item:
        case hud::Control::radial_hub:
            break;
        default:
            add(control.control, control.index, control.rect);
            break;
        }
    }
    if (!overlay.hud.radial)
        return words;
    const auto& ring = *overlay.hud.radial;
    const hud::Rect whole{
        ring.centre.x - ring.outer_radius,
        ring.centre.y - ring.outer_radius,
        2 * ring.outer_radius,
        2 * ring.outer_radius
    };
    for (const auto& wedge : ring.wedges)
        add(hud::Control::radial_item, static_cast<uint8_t>(wedge.item), whole);
    return words;
}

/// Checks a window's words in a language.
void words_show_whole(
    const Window& window, const std::string& catalogue_file, const languages::Language& language
) {
    languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add(catalogue_file));
    languages::set_interface_language(&catalogue, language);
    touch::Overlay overlay{};
    touch::View view{
        .width = window.width,
        .height = window.height,
        .finger = window.finger,
        .pad = window.pad,
        .faction = "veringame",
        .phone = window.phone
    };
    hud::GroupTally groups{};
    for (std::size_t group = 1; group <= 9; ++group)
        groups.add(group, false);
    touch::set_groups(overlay, groups);
    touch::refresh(overlay, view);
    const auto press = [&](int phase, int x, int y) {
        (void)touch::on_finger(overlay, phase, 0, x, y);
        touch::refresh(overlay, view);
    };
    if (window.open == Open::sheet) {
        const auto button = window.phone ? hud::Control::menu : hud::Control::speed;
        for (std::size_t at = 0; at < overlay.frame.control_count; ++at) {
            const auto& control = overlay.frame.controls[at];
            if (control.control != button)
                continue;
            const hud::Rect button_at = control.rect;
            press(1, button_at.x + 4, button_at.y + 4);
            press(2, button_at.x + 4, button_at.y + 4);
            break;
        }
        OA_CHECK(overlay.frame.sheet.width > 0);
    }
    if (window.open == Open::ring) {
        press(1, window.width / 2, window.height / 2);
        view.now_ms = 1000;
        touch::refresh(overlay, view);
        press(2, window.width / 2, window.height / 2);
        OA_CHECK(overlay.hud.radial.has_value());
    }
    if (window.pad && !window.finger) {
        constexpr int right_shoulder = 10;
        (void)touch::on_pad(overlay, right_shoulder, true, window.width / 2, window.height / 2);
        touch::refresh(overlay, view);
        OA_CHECK(overlay.hud.radial.has_value());
    }
    const auto whole = painted(overlay, window);
    const auto words = words_on(overlay);
    OA_CHECK(!words.empty());
    for (const auto& word : words) {
        std::string shown(catalogue.text(word.lookup, language));
        if (shown == word.lookup)
            shown = word.plain;
        languages::InterfaceText longer;
        OA_CHECK(longer.add(catalogue_file));
        std::string entry = "[" + word.lookup + "]\n\t{\n\t";
        entry += std::string(language.tag) + "=" + shown + "W;\n\t}\n";
        OA_CHECK(longer.add(entry));
        languages::set_interface_language(&longer, language);
        const bool shows = differs(whole, painted(overlay, window), window.width, word.at);
        if (!shows)
            std::printf(
                "labels: %s, %.*s: \"%s\" is cut\n",
                window.name,
                static_cast<int>(language.tag.size()),
                language.tag.data(),
                shown.c_str()
            );
        OA_CHECK(shows);
    }
    languages::set_interface_language(nullptr, language);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: oa-kingdoms-ui-touch-labels-test INTERFACE_TDF\n");
        return 2;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    OA_CHECK(!bytes.empty());
    for (const std::string_view tag : {"en", "de", "fr", "es", "it"}) {
        const auto* language = languages::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language == nullptr)
            continue;
        for (const auto& window : windows)
            words_show_whole(window, bytes, *language);
    }
    return oa::test::check_exit_status();
}
