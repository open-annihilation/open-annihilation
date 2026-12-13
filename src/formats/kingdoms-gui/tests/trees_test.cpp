// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every shipped screen, read through the same archive order the game uses.
// One screen is refused because a length stops inside a token. Each screen
// that parses matches a pinned count of controls by kind and a digest of
// its canonical tree. A handful of fields are also checked on the controls.
#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/kingdoms_gui.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::base::bytes::DecodeCode;
using oa::formats::kingdoms_gui::Fault;
using oa::formats::kingdoms_gui::Kind;
using oa::formats::kingdoms_gui::Widget;
using oa::formats::kingdoms_gui::parse;
using oa::formats::kingdoms_gui::to_json;
using oa::formats::kingdoms_gui::tokens;

constexpr int kKindCount = 22;

struct ScreenPin {
    const char* stem{};
    const char* digest{};
    int32_t count[kKindCount]{};
};

constexpr ScreenPin kPins[] = {
#include "screen_pins.inc"
};

static_assert(sizeof(kPins) / sizeof(kPins[0]) == 111);

std::string stem_of(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const auto dot = name.rfind('.');
    if (dot != std::string_view::npos)
        name = name.substr(0, dot);
    return std::string(name);
}

std::string join(const std::vector<std::string>& parts) {
    std::string text;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (index != 0)
            text.push_back(' ');
        text += parts[index];
    }
    return text;
}

const ScreenPin* find_pin(std::string_view stem) {
    for (const ScreenPin& pin : kPins) {
        if (stem == pin.stem)
            return &pin;
    }
    return nullptr;
}

std::string digest_of(std::string_view json) {
    const auto bytes =
        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(json.data()), json.size());
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::digest_of(bytes));
    return std::string(hex.data(), hex.size());
}

void tally(const Widget& widget, int32_t (&counts)[kKindCount]) {
    const auto code = static_cast<int32_t>(widget.kind);
    if (code >= 0 && code < kKindCount)
        ++counts[code];
    for (const Widget& child : widget.children)
        tally(child, counts);
}

const Widget* find_named(const Widget& widget, std::string_view name, Kind kind) {
    if (widget.kind == kind && widget.name.text == name)
        return &widget;
    for (const Widget& child : widget.children) {
        if (const Widget* found = find_named(child, name, kind))
            return found;
    }
    return nullptr;
}

bool matching_list(const Widget& widget) {
    if (widget.kind == Kind::list_box && widget.format_version == 2 &&
        widget.selected_colour.kind == 3 && widget.selected_colour.component[0] == 255 &&
        widget.selected_colour.component[1] == 0 && widget.selected_colour.component[2] == 0 &&
        widget.selected_colour.component[3] == 255)
        return true;
    for (const Widget& child : widget.children) {
        if (matching_list(child))
            return true;
    }
    return false;
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Kingdoms screen files");

    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto names = store.list_effective("guis", ".gui");
    OA_CHECK(names.size() == 112);

    bool saw_desktop = false;
    bool saw_ready = false;
    bool saw_slider = false;
    bool saw_stage = false;
    bool saw_chat = false;
    bool saw_play = false;
    bool saw_list = false;
    bool saw_progress = false;
    bool saw_edit = false;
    bool saw_cut = false;
    bool saw_cancel = false;
    int parsed = 0;

    for (const std::string& name : names) {
        const auto data = store.read(name);
        const std::string_view text(
            reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size()
        );
        const auto decoded = parse(text);
        const std::string stem = stem_of(name);
        if (stem == "byhouse0") {
            saw_cut = true;
            if (decoded.ok() || decoded.error.code != DecodeCode::malformed ||
                decoded.error.detail != static_cast<uint16_t>(Fault::mid_token) ||
                decoded.error.offset != 118) {
                std::fprintf(
                    stderr,
                    "byhouse0: refused=%d code=%u detail=%u offset=%llu\n",
                    decoded.ok() ? 0 : 1,
                    decoded.ok() ? 0U : static_cast<unsigned>(decoded.error.code),
                    decoded.ok() ? 0U : decoded.error.detail,
                    decoded.ok() ? 0ULL : static_cast<unsigned long long>(decoded.error.offset)
                );
                OA_CHECK(!decoded.ok());
                OA_CHECK(decoded.error.detail == static_cast<uint16_t>(Fault::mid_token));
                OA_CHECK(decoded.error.offset == 118);
            }
            continue;
        }
        if (!decoded.ok()) {
            std::fprintf(
                stderr,
                "%s: refused at %llu (%s)\n",
                stem.c_str(),
                static_cast<unsigned long long>(decoded.error.offset),
                decoded.error.message
            );
            OA_CHECK(decoded.ok());
            continue;
        }
        ++parsed;
        const ScreenPin* pin = find_pin(stem);
        if (pin == nullptr) {
            std::fprintf(stderr, "%s: no pinned digest\n", stem.c_str());
            OA_CHECK(pin != nullptr);
            continue;
        }
        int32_t counts[kKindCount] = {};
        for (const Widget& root : decoded.value->roots)
            tally(root, counts);
        for (int kind = 0; kind < kKindCount; ++kind) {
            if (counts[kind] != pin->count[kind]) {
                std::fprintf(
                    stderr,
                    "%s: kind %d count %d, pinned %d\n",
                    stem.c_str(),
                    kind,
                    counts[kind],
                    pin->count[kind]
                );
                OA_CHECK(counts[kind] == pin->count[kind]);
            }
        }
        const std::string digest = digest_of(to_json(*decoded.value));
        if (digest != pin->digest) {
            std::fprintf(stderr, "%s: digest %s\n", stem.c_str(), digest.c_str());
            OA_CHECK(digest == pin->digest);
        }
        const auto emitted = tokens(*decoded.value);
        const auto again = parse(join(emitted));
        if (!again.ok() || to_json(*again.value) != to_json(*decoded.value) ||
            tokens(*again.value) != emitted) {
            std::fprintf(
                stderr, "%s: parsing the re-emitted tokens changed the tree\n", stem.c_str()
            );
            OA_CHECK(again.ok());
        }

        for (const Widget& root : decoded.value->roots) {
            if (stem == "araingame" && root.kind == Kind::panel &&
                root.name.text == "InGameDesktop") {
                saw_desktop = true;
                OA_CHECK(root.format_version == 1);
                OA_CHECK(root.record_version == 2);
            }
            if (stem == "battlemenumulti") {
                if (const Widget* ready = find_named(root, "PlayerReady", Kind::check_box)) {
                    saw_ready = true;
                    OA_CHECK(ready->caption_inset == 6);
                }
                if (const Widget* slider = find_named(root, "slider", Kind::slider)) {
                    saw_slider = true;
                    OA_CHECK(slider->maximum == 100);
                    OA_CHECK(slider->step == 1);
                }
                if (const Widget* stage = find_named(root, "PlayerColor", Kind::stage_button)) {
                    saw_stage = true;
                    OA_CHECK(stage->latched_state == 2);
                    OA_CHECK(stage->latched_text == -1);
                }
                if (const Widget* chat = find_named(root, "Chat", Kind::single_edit)) {
                    saw_chat = true;
                    OA_CHECK(chat->edit_text.text.empty());
                    OA_CHECK(chat->text_width == 18);
                    OA_CHECK(chat->repeat_period == 16);
                }
            }
            if (stem == "battlemenusingle" && root.help.text.text == "#Enter#Play#Esc#Previous") {
                saw_play = true;
                OA_CHECK(root.enter_key == "Play");
                OA_CHECK(root.escape_key == "Previous");
            }
            if (matching_list(root))
                saw_list = true;
            if (stem == "byupdateconsole") {
                if (const Widget* progress = find_named(root, "ProgressBar", Kind::progress)) {
                    saw_progress = true;
                    OA_CHECK(progress->value == 50);
                    OA_CHECK(progress->range == 100);
                    OA_CHECK(progress->reverse == 0);
                }
            }
            if (stem == "bygatheringcreatedialogue") {
                if (const Widget* edit = find_named(root, "GatheringDesc", Kind::edit_box)) {
                    saw_edit = true;
                    OA_CHECK(edit->edit_text.text.empty());
                    OA_CHECK(edit->inset == 6);
                    OA_CHECK(edit->measured == 12);
                }
            }
            if (stem == "byloginconsole" && root.escape_key == "Cancel\r\n")
                saw_cancel = true;
        }
    }

    OA_CHECK(parsed == 111);
    OA_CHECK(saw_desktop);
    OA_CHECK(saw_ready);
    OA_CHECK(saw_slider);
    OA_CHECK(saw_stage);
    OA_CHECK(saw_chat);
    OA_CHECK(saw_play);
    OA_CHECK(saw_list);
    OA_CHECK(saw_progress);
    OA_CHECK(saw_edit);
    OA_CHECK(saw_cut);
    OA_CHECK(saw_cancel);
    return oa::test::check_exit_status();
}
