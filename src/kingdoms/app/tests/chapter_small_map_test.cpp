// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The small map of a chapter lies on memory that the loading of the ground used
// last, which shows through the samples its picture leaves out. Each chapter is
// played from its book, and the finished picture is compared with the original's in
// the same chapter, where it is the same each time the chapter is played.
#include "match_setup.hpp"
#include "menu_play.hpp"

#include "oa/base/sha256.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

namespace {
using namespace oa::kingdoms::app;

constexpr std::string_view darien = "book of darien.tdf";
constexpr std::string_view plague = "the iron plague.tdf";

struct Chapter {
    std::string_view book{};
    uint32_t page{};
    std::string_view digest{}; ///< of the 126 rows of 126 samples in the original
};

constexpr Chapter chapters[] = {
    // On the file of the last ground picture, of 13297, 17915 and 26864 bytes.
    {darien, 33, "a2d24518f97a5a201477359e52cc1d86d0c9c5dcf08f58b5f4d85f1323eedcf6"},
    {plague, 13, "ea5157c08cab53a978372a9c51430ab6871f06de526784844d077ba7ee5ab658"},
    {plague, 16, "efab6f29aeee8b0abf7e69dd961012bcf9f11827d2a4f5691e886513c14dd1c9"},
    // On the reader's tables, after a file of 45281 bytes.
    {plague, 15, "0ad4ee5aaaee13e23502c4844c938bc54af6b3ed29f703de5d61020a97bffb2f"},
};

void check_chapter(const Chapter& chapter) {
    const auto home = oa::test::make_scratch_directory("kingdoms-small-map");
    {
        MenuPlay play;
        play.run.profiles = home;
        play.run.preferences_file = home / "options";
        play.run.progress[{"a", std::string(chapter.book)}] = chapter.page;
        OA_CHECK(play.hooks.create(&play.run));
        play.click(320, 300);
        play.key('a');
        if (chapter.book == plague)
            play.click(368, 236);
        play.key(menu_keys::enter);
        OA_CHECK(play.run.story && play.run.story->journal.page() == chapter.page);
        play.key(menu_keys::enter);
        for (int i = 0; i < 100 && !play.run.showing_battle; ++i)
            play.steps(1);
        const bool shown = play.run.showing_battle && play.run.battle && play.run.battle->state;
        OA_CHECK(shown);
        if (shown) {
            auto& match = *play.run.battle->state;
            const auto& radar = match.radar_images.setup();
            const auto& picture = radar.picture(radar.display.context, match.game.minimap);
            OA_CHECK(picture.width == 126 && picture.height == 126);
            const auto access = match.radar_images.access();
            const auto* pixels =
                static_cast<const uint8_t*>(access.resolve(access.context, picture.data));
            const auto digest = oa::base::sha256::to_hex(
                oa::base::sha256::digest_of(std::span{pixels, std::size_t{126} * 126})
            );
            const std::string_view text{digest.data(), digest.size()};
            if (text != chapter.digest)
                std::fprintf(
                    stderr,
                    "chapter %u: %.*s\n",
                    chapter.page,
                    static_cast<int>(text.size()),
                    text.data()
                );
            OA_CHECK(text == chapter.digest);
        }
    }
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
}

} // namespace

int main() {
    for (const auto& chapter : chapters)
        check_chapter(chapter);
    return oa::test::check_exit_status();
}
