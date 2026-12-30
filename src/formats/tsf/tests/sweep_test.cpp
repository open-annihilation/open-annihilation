// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads the five picture lists in the Kingdoms installation.

#include "oa/formats/hpi.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace tsf = oa::formats::tsf;

namespace {

struct Pin {
    const char* path = nullptr;
    const char* sequence = nullptr;
    const char* names = nullptr;
    int frames = 0;
    int keyed_prefix = 0;
};

// names is one picture name per frame, separated by spaces. keyed_prefix
// frames name colour 9; the rest use the default.
constexpr Pin kLists[] = {
    {"anims/titlescreen.tsf", "JPGTest", "TitleScreen.jpg TitleScreen.jpg", 2, 0},
    {"anims/byprofilerewards.tsf", "BYPlayerMetaRankIcons", "medal01.png banner01.png", 2, 2},
    {"anims/bymetaplayer/bymetaplayer.tsf",
     "BYPlayerMetaRankIcons",
     "honor01.png honor02.png honor03.png honor04.png honor05.png honor06.png honor07.png "
     "honor08.png honor09.png honor10.png terror01.png terror02.png terror03.png terror04.png "
     "terror05.png terror06.png terror07.png terror08.png terror09.png terror10.png",
     20,
     20},
    {"anims/png banners/byadbanners.tsf",
     "BYAdBanners",
     "BYBeta.png Cavedog.png Cavedog.png CDGear.png BYBeta.png",
     5,
     0},
    {"anims/png ranks/byplayerrankicons.tsf",
     "BYPlayerRankIcons",
     "guest.png man.png chicken.png bone.png generic01.png generic02.png generic03.png "
     "generic04.png generic05.png generic06.png generic07.png generic08.png fire01.png fire02.png "
     "fire03.png fire04.png fire05.png fire06.png fire07.png fire08.png earth01.png earth02.png "
     "earth03.png earth04.png earth05.png earth06.png earth07.png earth08.png jungle01.png "
     "jungle02.png jungle03.png jungle04.png jungle05.png jungle06.png jungle07.png jungle08.png "
     "water01.png water02.png water03.png water04.png water05.png water06.png water07.png "
     "water08.png Aramon.png Veruna.png Zhon.png Taros.png eye.png",
     49,
     4},
};

std::string fold(std::string_view path) {
    std::string out;
    out.reserve(path.size());
    for (unsigned char character : path) {
        if (character == '\\')
            character = '/';
        else if (character >= 'A' && character <= 'Z')
            character = static_cast<unsigned char>(character - 'A' + 'a');
        out.push_back(static_cast<char>(character));
    }
    return out;
}

bool ends_with(std::string_view text, std::string_view suffix) {
    return text.size() >= suffix.size() && text.substr(text.size() - suffix.size()) == suffix;
}

std::vector<std::string_view> words(std::string_view text) {
    std::vector<std::string_view> parts;
    std::size_t at = 0;
    while (at < text.size()) {
        while (at < text.size() && text[at] == ' ')
            ++at;
        if (at >= text.size())
            break;
        const auto end = text.find(' ', at);
        parts.push_back(
            text.substr(at, end == std::string_view::npos ? text.size() - at : end - at)
        );
        if (end == std::string_view::npos)
            break;
        at = end + 1;
    }
    return parts;
}

void expect_list(const oa::AssetStore& store, const Pin& pin) {
    oa::AssetData data;
    try {
        data = store.read(pin.path);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s: %s\n", pin.path, error.what());
        OA_CHECK(false);
        return;
    }
    const auto text =
        std::string_view(reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size());
    const auto parsed = tsf::parse(text);
    if (!parsed.ok()) {
        std::fprintf(stderr, "%s: %s\n", pin.path, parsed.error->message.c_str());
        OA_CHECK(parsed.ok());
        return;
    }
    OA_CHECK(parsed.sequences.size() == 1);
    if (parsed.sequences.size() != 1)
        return;
    const auto& sequence = parsed.sequences[0];
    OA_CHECK(sequence.name == pin.sequence && !sequence.looping);
    OA_CHECK(static_cast<int>(sequence.frames.size()) == pin.frames);
    const auto names = words(pin.names);
    OA_CHECK(names.size() == sequence.frames.size());
    for (std::size_t index = 0; index < sequence.frames.size() && index < names.size(); ++index) {
        const auto& frame = sequence.frames[index];
        OA_CHECK(frame.delay == 0 && frame.layers.size() == 1);
        if (frame.layers.size() != 1)
            continue;
        const auto& layer = frame.layers[0];
        const auto key =
            index < static_cast<std::size_t>(pin.keyed_prefix) ? 9 : tsf::default_colour_key;
        OA_CHECK(layer.anchor_x == 0 && layer.anchor_y == 0);
        OA_CHECK(layer.colour_key == key);
        OA_CHECK(layer.filename == names[index]);
    }
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("Kingdoms picture lists");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    OA_CHECK(store.mount_paths().size() == 16);

    std::map<std::string, int> found;
    for (std::size_t mount = 0; mount < store.mount_paths().size(); ++mount) {
        for (const auto& entry : store.mounted(mount).entries()) {
            const auto folded = fold(entry.path);
            if (ends_with(folded, ".tsf"))
                found.emplace(folded, 1);
        }
    }
    OA_CHECK(found.size() == 5);
    for (const auto& pin : kLists)
        OA_CHECK(found.count(pin.path) == 1);

    int frames = 0;
    int layers = 0;
    for (const auto& pin : kLists) {
        expect_list(store, pin);
        frames += pin.frames;
        layers += pin.frames;
    }
    OA_CHECK(frames == 78 && layers == 78);

    if (oa::test::failed_checks() == 0)
        std::printf("Kingdoms picture lists: 5 sequences, 78 frames\n");
    return oa::test::check_exit_status();
}
