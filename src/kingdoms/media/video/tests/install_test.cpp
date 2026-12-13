// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed movies named by the published paths. Names are compared
// without regard to case. A side has a movie when Movies holds a file whose
// name is that side's name plus .bik; the published pattern must name it.
// The interface movie is the numbered piece files, from 1.

#include "oa/kingdoms/media/video.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace video = oa::kingdoms::media::video;

char upper_ascii(char value) {
    return value >= 'a' && value <= 'z' ? static_cast<char>(value - 'a' + 'A') : value;
}

bool equal_ci(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (upper_ascii(left[index]) != upper_ascii(right[index]))
            return false;
    }
    return true;
}

fs::path child_ci(const fs::path& directory, std::string_view name) {
    if (!fs::is_directory(directory))
        return {};
    for (const fs::directory_entry& entry : fs::directory_iterator(directory)) {
        if (equal_ci(entry.path().filename().string(), name))
            return entry.path();
    }
    return {};
}

bool file_ci(const fs::path& root, std::string_view published) {
    fs::path current = root;
    std::string part;
    const auto step = [&]() {
        if (part.empty())
            return true;
        current = child_ci(current, part);
        part.clear();
        return !current.empty();
    };
    for (char ch : published) {
        if (ch == '\\' || ch == '/') {
            if (!step())
                return false;
        } else {
            part.push_back(ch);
        }
    }
    if (!step())
        return false;
    return fs::is_regular_file(current);
}

std::string side_movie_path(std::string_view name) {
    const std::string_view pattern = video::side_movie_pattern;
    const auto mark = pattern.find("%s");
    OA_CHECK(mark != std::string_view::npos);
    if (mark == std::string_view::npos)
        return {};
    std::string path;
    path.reserve(pattern.size() - 2 + name.size());
    path.append(pattern.substr(0, mark));
    path.append(name);
    path.append(pattern.substr(mark + 2));
    return path;
}

bool piece_number(std::string_view file, int& number) {
    constexpr std::string_view kPrefix = "FTUIMovie";
    constexpr std::string_view kSuffix = ".bik";
    if (file.size() <= kPrefix.size() + kSuffix.size())
        return false;
    if (!equal_ci(file.substr(0, kPrefix.size()), kPrefix))
        return false;
    if (!equal_ci(file.substr(file.size() - kSuffix.size()), kSuffix))
        return false;
    const std::string_view digits =
        file.substr(kPrefix.size(), file.size() - kPrefix.size() - kSuffix.size());
    if (digits.empty())
        return false;
    int value = 0;
    for (char ch : digits) {
        if (ch < '0' || ch > '9')
            return false;
        value = value * 10 + (ch - '0');
    }
    number = value;
    return value > 0;
}

void check_fixed_paths(const fs::path& root) {
    const std::string_view paths[] = {
        video::intro_movie,
        video::credits_movie,
        video::victory_movie,
        video::post_credits_movie,
        video::load_screen_movie,
    };
    for (const std::string_view path : paths)
        OA_CHECK(file_ci(root, path));
}

void check_side_movies(const fs::path& root) {
    oa::AssetStore store(root);
    store.discover(oa::kingdoms_discovery_plan());
    const oa::AssetData file = store.read("gamedata/sidedata.tdf");
    oa::kingdoms::data::defs_sides::SideTable table;
    OA_CHECK(
        oa::kingdoms::data::defs_sides::load_text(
            reinterpret_cast<const char*>(file.bytes.data()),
            static_cast<uint32_t>(file.bytes.size()),
            &table,
            nullptr
        )
    );

    const fs::path movies = child_ci(root, "Movies");
    OA_CHECK(fs::is_directory(movies));
    std::vector<std::string> loose;
    if (fs::is_directory(movies)) {
        for (const fs::directory_entry& entry : fs::directory_iterator(movies)) {
            if (entry.is_regular_file())
                loose.push_back(entry.path().filename().string());
        }
    }

    int matched = 0;
    for (int32_t index = 0; index < table.count; ++index) {
        const char* raw = table.sides[index].name;
        const std::string_view name(raw, ::strnlen(raw, sizeof table.sides[index].name));
        if (name.empty())
            continue;
        std::string stem(name);
        stem.append(".bik");
        bool has_movie = false;
        for (const std::string& file_name : loose) {
            if (equal_ci(file_name, stem)) {
                has_movie = true;
                break;
            }
        }
        if (!has_movie)
            continue;
        const std::string path = side_movie_path(name);
        OA_CHECK(file_ci(root, path));
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
        ++matched;
    }
    std::printf("side movies %d\n", matched);
    OA_CHECK(matched > 0);
}

void check_interface_pieces(const fs::path& root) {
    const fs::path folder = child_ci(child_ci(root, "Boneyards"), "Metagame");
    OA_CHECK(fs::is_directory(folder));
    std::vector<int> numbers;
    if (fs::is_directory(folder)) {
        for (const fs::directory_entry& entry : fs::directory_iterator(folder)) {
            if (!entry.is_regular_file())
                continue;
            int number = 0;
            if (piece_number(entry.path().filename().string(), number))
                numbers.push_back(number);
        }
    }
    OA_CHECK(static_cast<int>(numbers.size()) == video::interface_movie_pieces);
    for (int number = 1; number <= video::interface_movie_pieces; ++number) {
        bool found = false;
        for (int seen : numbers) {
            if (seen == number)
                found = true;
        }
        OA_CHECK(found);
    }
    std::printf("interface pieces %d\n", video::interface_movie_pieces);
}

} // namespace

int main() {
    const fs::path root = oa::test::require_kingdoms_game_directory("Kingdoms movies");
    check_fixed_paths(root);
    check_side_movies(root);
    check_interface_pieces(root);
    return oa::test::check_exit_status();
}
