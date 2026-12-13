// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/tsf.hpp"

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace tsf = oa::formats::tsf;

namespace {

void require(bool condition, std::string_view message) {
    if (!condition)
        throw std::runtime_error(std::string(message));
}

void fields_defaults_and_order() {
    constexpr std::string_view text = R"(
        [Second]
        {
            [Frame0]
            {
                [Layer0]
                {
                    Filename = b.png;
                }
            }
        }
        [First]
        {
            Looping = 1;
            [frame0]
            {
                Delay = 3;
                [Layer1]
                {
                    AnchorX = 2;
                    AnchorY = 4;
                    XColor = 7;
                    Filename = second.png;
                }
                [Layer0]
                {
                    Filename = first.png;
                }
            }
        }
    )";
    const auto parsed = tsf::parse(text);
    require(parsed.ok(), parsed.error ? parsed.error->message : "two sections did not parse");
    require(parsed.sequences.size() == 2, "the two sections were not both kept");
    require(
        parsed.sequences[0].name == "Second" && !parsed.sequences[0].looping &&
            parsed.sequences[0].frames.size() == 1 && parsed.sequences[0].frames[0].delay == 0 &&
            parsed.sequences[0].frames[0].layers.size() == 1 &&
            parsed.sequences[0].frames[0].layers[0].filename == "b.png" &&
            parsed.sequences[0].frames[0].layers[0].colour_key == tsf::default_colour_key &&
            parsed.sequences[0].frames[0].layers[0].anchor_x == 0,
        "a section without XColor or anchors did not keep the defaults"
    );
    const auto& frame = parsed.sequences[1].frames[0];
    require(
        parsed.sequences[1].name == "First" && parsed.sequences[1].looping && frame.delay == 3 &&
            frame.layers.size() == 2 && frame.layers[0].filename == "first.png" &&
            frame.layers[0].colour_key == tsf::default_colour_key &&
            frame.layers[1].filename == "second.png" && frame.layers[1].colour_key == 7 &&
            frame.layers[1].anchor_x == 2 && frame.layers[1].anchor_y == 4,
        "frames or layers were not taken in index order"
    );
}

void looping_only_when_one() {
    const auto off = tsf::parse("[S]{ Looping = 2; [Frame0]{ [Layer0]{ Filename = a.png; } } }");
    require(off.ok() && !off.sequences[0].looping, "Looping 2 was treated as looping");
    const auto on = tsf::parse("[S]{ Looping = 1; [Frame0]{ [Layer0]{ Filename = a.png; } } }");
    require(on.ok() && on.sequences[0].looping, "Looping 1 was not looping");
    const auto zero = tsf::parse("[S]{ Looping = 0; [Frame0]{ [Layer0]{ Filename = a.png; } } }");
    require(zero.ok() && !zero.sequences[0].looping, "Looping 0 was treated as looping");
}

void gap_stops_the_run() {
    const auto skipped = tsf::parse("[S]{ [Frame1]{ [Layer0]{ Filename = a.png; } } }");
    require(
        skipped.ok() && skipped.sequences.size() == 1 && skipped.sequences[0].frames.empty(),
        "a section with Frame1 and no Frame0 kept a frame"
    );
    const auto layer = tsf::parse("[S]{ [Frame0]{ [Layer1]{ Filename = b.png; } } }");
    require(
        layer.ok() && layer.sequences[0].frames.size() == 1 &&
            layer.sequences[0].frames[0].layers.empty(),
        "a frame with Layer1 and no Layer0 kept a layer"
    );
}

void filename_is_cut_at_254() {
    const std::string long_name(300, 'a');
    const auto parsed = tsf::parse("[S]{ [Frame0]{ [Layer0]{ Filename = " + long_name + "; } } }");
    require(
        parsed.ok() &&
            parsed.sequences[0].frames[0].layers[0].filename.size() == tsf::filename_chars,
        "a picture name was not cut at 254 characters"
    );
}

void bad_text_and_too_many_layers() {
    const auto bad = tsf::parse("[S]{ Looping = 1");
    require(
        !bad.ok() && bad.error->code == tsf::ErrorCode::malformed && !bad.error->message.empty() &&
            bad.sequences.empty(),
        "text that is not TDF was accepted"
    );

    std::string text = "[S]{\n[Frame0]{\n";
    for (int index = 0; index < 257; ++index)
        text += "[L" + std::to_string(index) + "]{ Filename = a.png; }\n";
    text += "}\n}\n";
    const auto over = tsf::parse(text);
    require(
        !over.ok() && over.error->code == tsf::ErrorCode::limit && over.sequences.empty(),
        "a frame with more than 256 children was accepted"
    );
}

} // namespace

int main() {
    try {
        fields_defaults_and_order();
        looping_only_when_one();
        gap_stops_the_run();
        filename_is_cut_at_254();
        bad_text_and_too_many_layers();
    } catch (const std::exception& error) {
        std::cerr << "formats-tsf test failure: " << error.what() << '\n';
        return 1;
    }
    std::cout << "formats-tsf tests passed\n";
    return 0;
}
