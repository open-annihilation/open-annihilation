// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Decodes every Bink picture in the Kingdoms installation. FTUIMovie1 through
// FTUIMovie5 are one movie cut every mebibyte. Pieces 2 to 5 do not start
// with the picture signature, so each is refused on its own. The first piece
// ends before its last frame; its complete pictures are drawn and the next
// frame is reported short. The five pieces are joined and played below.
// Ten movies pin the SHA-256 of each frame's checksum, and together they use
// every block kind the installation uses. A frame checksum is the 64-bit
// FNV-1a of its blue, green, red and zero bytes read as little-endian 64-bit
// words.

#include "oa/base/sha256.hpp"
#include "oa/formats/bink.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace sha256 = oa::base::sha256;
namespace bink = oa::formats::bink;

constexpr uint64_t kFnvOffset = 0xcbf29ce484222325ULL;
constexpr uint64_t kFnvPrime = 0x100000001b3ULL;
constexpr uint32_t kShortMovieFrames = 239;

struct FramePin {
    std::string_view file;
    uint32_t index{};
    std::string_view sha256;
};

constexpr FramePin kFramePins[] = {
    {"Movies/Gui/SNORT4.BIK",
     0,
     "8f2f66b997dbd7883f7f5a8e5228dcde7ea4f935e88f320941dcee7717b95193"},
    {"Movies/Gui/GIRL4.BIK", 0, "8629d6e0c813a4ccf0cc7e13cce4e42bdaf85c83d02d076fdf27813232c46758"},
    {"Movies/Gui/machine4.bik",
     0,
     "b5d5ef6f19dafc0ef50767ab90253b7d2257f95d21dd4c9fbe4938bfc453f4e5"},
    {"Movies/Gui/KNIGHT4.BIK",
     0,
     "db6a00d764646f18264390ad5e87d1478d1d81cbb28d08175319f94234360c90"},
    {"Movies/Gui/SNORT5.BIK",
     0,
     "3f0e1d0ca0962fdc29ad7924dc5c0a0cabd3c4760139c6d3756a28bdf858b716"},
    {"Movies/Gui/SNORT5.BIK",
     1,
     "8e5febf2c7e3b454f570a1478f64612edc22bb2c157fd22243fbf76cbfb47053"},
    {"Movies/Gui/SNORT5.BIK",
     2,
     "29c0f3409925da81772b83188e612a3b913e60d668d70da5c224c89a5389c569"},
    {"Movies/Zhon.bik", 0, "0b150fd32588b1daca5569992ebe559c0102c837306b1af4c44d35128ec58366"},
    {"Movies/Zhon.bik", 1, "74855a5e17b4e0db68736fef774ac8f714ad5374cf8e0bf4b26d8d2dce773dcc"},
};

// Each digest is the SHA-256 of that movie's per-frame checksums. An empty
// digest is reported, not compared.
struct MoviePin {
    std::string_view file;
    std::string_view digest;
};

constexpr MoviePin kMoviePins[] = {
    {"Movies/Gui/SNORT4.BIK", "fe983c5924322d6dd09ffbc027ad72aaf811e0e10cf35745bd3b3e4fc93a4d02"},
    {"Movies/Gui/SNORT5.BIK", "21f52975b645dde069b369c21c8b115b8f6074b6783200e98c434009f5aaf634"},
    {"Movies/Gui/KNIGHT4.BIK", "4f07c3f99539e060c97cad40eaf5ccd0c1cef449bd811ddbb2f072d188791183"},
    {"Movies/Gui/GIRL5.BIK", "a18b73d24839c8d57ccf4bac6a289e985a7adcf8d81e0edc6e18f7882d607815"},
    {"Movies/Gui/machine7.bik", "a932502f1072866e48e01b05832daa89bbb813ec165488b69f2405364fe096bb"},
    {"Movies/Gui/Loadscreen.bik",
     "e38de268096340c7c05511ddce3e60c9301bde710d966df8002052c1df70560f"},
    {"Movies/Zhon.bik", "3c6a4eb9a6a135f2c9dd6d923af76384d9121ae41ca360ac573cfa71e20170b9"},
    {"Movies/CREDITS.BIK", "33ac38985d9f307538ea2d6a25ff53cb3092b8ebd7c1887990a160b880924685"},
    {"Movies/TakMission19_ph.bik",
     "890df2a2f31c004414990331c94a6626d69460df2ca06cbda1990f25840bb6b2"},
    {"Movies/VICTORY.BIK", "9fc6e69ed5449ec7c7b9e06533dc2f1ebf068e217e2910b2ff478f4e74ccae92"},
};

constexpr std::string_view kNotPictures[] = {
    "FTUIMovie2.bik",
    "FTUIMovie3.bik",
    "FTUIMovie4.bik",
    "FTUIMovie5.bik",
};

int failures = 0;

bool check(bool condition, const std::string& what) {
    if (!condition) {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
    return condition;
}

char upper_ascii(char value) {
    return value >= 'a' && value <= 'z' ? static_cast<char>(value - 'a' + 'A') : value;
}

bool equal_ci(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (size_t index = 0; index < left.size(); ++index) {
        if (upper_ascii(left[index]) != upper_ascii(right[index]))
            return false;
    }
    return true;
}

bool ends_ci(std::string_view text, std::string_view suffix) {
    if (text.size() < suffix.size())
        return false;
    return equal_ci(text.substr(text.size() - suffix.size()), suffix);
}

std::string hex(const sha256::Digest& digest) {
    const auto text = sha256::to_hex(digest);
    return std::string(text.begin(), text.end());
}

uint64_t frame_checksum(std::span<const uint8_t> bytes) {
    uint64_t checksum = kFnvOffset;
    for (size_t at = 0; at + 8 <= bytes.size(); at += 8) {
        uint64_t word = 0;
        for (size_t byte = 8; byte-- > 0;)
            word = (word << 8) | bytes[at + byte];
        checksum = (checksum ^ word) * kFnvPrime;
    }
    return checksum;
}

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return {};
    file.seekg(0, std::ios::end);
    const auto size = file.tellg();
    if (size < 0)
        return {};
    file.seekg(0);
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (!bytes.empty())
        file.read(
            reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    if (!file)
        return {};
    return bytes;
}

const char* error_name(bink::Error error) {
    switch (error) {
    case bink::Error::none:
        return "none";
    case bink::Error::not_bink:
        return "not_bink";
    case bink::Error::truncated:
        return "truncated";
    case bink::Error::unsupported:
        return "unsupported";
    case bink::Error::bad_frame:
        return "bad_frame";
    case bink::Error::limits:
        return "limits";
    }
    return "unknown";
}

void add_counts(bink::BlockCounts& dest, const bink::BlockCounts& more) {
    for (size_t index = 0; index < dest.kinds.size(); ++index) {
        dest.kinds[index] += more.kinds[index];
        dest.scaled[index] += more.scaled[index];
    }
}

std::string counts_text(const bink::BlockCounts& counts) {
    std::string text;
    for (size_t index = 0; index < counts.kinds.size(); ++index) {
        if (counts.kinds[index] == 0)
            continue;
        text += " k";
        text += static_cast<char>('0' + index);
        text += '=';
        text += std::to_string(counts.kinds[index]);
    }
    for (size_t index = 0; index < counts.scaled.size(); ++index) {
        if (counts.scaled[index] == 0)
            continue;
        text += " s";
        text += static_cast<char>('0' + index);
        text += '=';
        text += std::to_string(counts.scaled[index]);
    }
    return text;
}

} // namespace

int main() {
    const std::filesystem::path root =
        oa::test::require_kingdoms_game_directory("decoding Kingdoms movies");
    int pictures = 0;
    int refused = 0;
    bink::BlockCounts all;
    bink::BlockCounts pinned;
    std::vector<std::pair<std::string, bink::BlockCounts>> seen;
    for (std::filesystem::recursive_directory_iterator it(root), end; it != end; ++it) {
        if (!it->is_regular_file())
            continue;
        const auto name = it->path().filename().string();
        if (!ends_ci(name, ".bik"))
            continue;
        const auto relative = it->path().lexically_relative(root).generic_string();
        const std::vector<uint8_t> bytes = read_file(it->path());
        if (!check(!bytes.empty(), relative + " could not be read"))
            continue;
        bool not_picture = false;
        for (const std::string_view exception : kNotPictures) {
            if (equal_ci(name, exception))
                not_picture = true;
        }
        bink::Reader reader;
        const bink::Error opened = bink::Reader::open(bytes, reader);
        if (not_picture) {
            check(opened == bink::Error::not_bink, relative + " opened as " + error_name(opened));
            ++refused;
            continue;
        }
        if (!check(opened == bink::Error::none, relative + " did not open: " + error_name(opened)))
            continue;
        ++pictures;
        const bool short_movie = equal_ci(name, "FTUIMovie1.bik");
        sha256::Hasher digest;
        bink::Frame frame;
        uint32_t drawn = 0;
        const uint32_t frames = reader.movie().frame_count;
        for (uint32_t index = 0; index < frames; ++index) {
            const bink::Error error = reader.decode(index, frame);
            if (short_movie && error == bink::Error::truncated) {
                check(
                    index == kShortMovieFrames,
                    relative + " ended at frame " + std::to_string(index)
                );
                break;
            }
            if (!check(
                    error == bink::Error::none,
                    relative + " frame " + std::to_string(index) + " " + error_name(error) + " " +
                        reader.detail()
                ))
                break;
            if (reader.movie().audio_track_count != 0) {
                check(
                    frame.sound.size() == reader.movie().audio_track_count,
                    relative + " frame " + std::to_string(index) + " sound tracks " +
                        std::to_string(frame.sound.size())
                );
                for (const bink::Sound& sound : frame.sound) {
                    const bool rate_ok =
                        sound.rate == 22050 || sound.rate == 22254 || sound.rate == 44100;
                    check(rate_ok, relative + " sample rate " + std::to_string(sound.rate));
                    check(
                        sound.channels == 1 || sound.channels == 2,
                        relative + " channels " + std::to_string(sound.channels)
                    );
                }
            }
            ++drawn;
            for (const FramePin& pin : kFramePins) {
                if (pin.index != index || !ends_ci(relative, pin.file))
                    continue;
                const std::string got = hex(sha256::digest_of(frame.pixels));
                check(
                    got == pin.sha256,
                    relative + " frame " + std::to_string(index) + " picture " + got
                );
            }
            const uint64_t checksum = frame_checksum(frame.pixels);
            std::array<uint8_t, 8> coded{};
            for (size_t byte = 0; byte < coded.size(); ++byte)
                coded[byte] = static_cast<uint8_t>(checksum >> (8 * byte));
            sha256::update(digest, coded);
        }
        if (short_movie)
            check(drawn == kShortMovieFrames, relative + " drew " + std::to_string(drawn));
        else
            check(
                drawn == frames,
                relative + " drew " + std::to_string(drawn) + " of " + std::to_string(frames)
            );
        const std::string movie_digest = hex(sha256::finish(digest));
        add_counts(all, reader.blocks());
        seen.push_back({relative, reader.blocks()});
        for (const MoviePin& pin : kMoviePins) {
            if (!ends_ci(relative, pin.file))
                continue;
            add_counts(pinned, reader.blocks());
            std::cout << relative << " frames=" << drawn << " digest=" << movie_digest
                      << counts_text(reader.blocks()) << '\n';
            if (!pin.digest.empty())
                check(movie_digest == pin.digest, relative + " digest " + movie_digest);
        }
    }
    check(pictures == 102, "decoded " + std::to_string(pictures) + " pictures");
    check(refused == 4, "refused " + std::to_string(refused) + " non-pictures");
    std::cout << "kinds" << counts_text(all) << '\n';
    for (size_t kind = 0; kind < all.kinds.size(); ++kind) {
        if (all.kinds[kind] == 0 || pinned.kinds[kind] != 0)
            continue;
        std::string witness;
        for (const auto& item : seen) {
            if (item.second.kinds[kind] != 0) {
                witness = item.first;
                break;
            }
        }
        check(
            false,
            "block kind " + std::to_string(kind) + " is missing from the pinned movies, seen in " +
                witness
        );
    }
    for (size_t kind = 0; kind < all.scaled.size(); ++kind) {
        if (all.scaled[kind] == 0 || pinned.scaled[kind] != 0)
            continue;
        std::string witness;
        for (const auto& item : seen) {
            if (item.second.scaled[kind] != 0) {
                witness = item.first;
                break;
            }
        }
        check(
            false,
            "scaled kind " + std::to_string(kind) + " is missing from the pinned movies, seen in " +
                witness
        );
    }
    std::vector<std::vector<uint8_t>> piece_storage;
    std::vector<std::span<const uint8_t>> piece_views;
    for (int piece = 1; piece <= 5; ++piece) {
        const auto path =
            root / "Boneyards" / "Metagame" / ("FTUIMovie" + std::to_string(piece) + ".bik");
        piece_storage.push_back(read_file(path));
        check(!piece_storage.back().empty(), path.string() + " could not be read");
    }
    if (piece_storage.size() == 5 && !piece_storage[0].empty()) {
        piece_views.reserve(piece_storage.size());
        for (const std::vector<uint8_t>& piece : piece_storage)
            piece_views.emplace_back(piece);
        std::vector<uint8_t> joined;
        check(bink::join(piece_views, joined) == bink::Error::none, "the cut movie did not join");
        bink::Reader movie;
        const bink::Error opened = bink::Reader::open(joined, movie);
        check(opened == bink::Error::none, std::string("joined movie ") + error_name(opened));
        check(movie.movie().frame_count == 1110, "joined movie frames");
        check(movie.movie().audio_track_count == 1, "joined movie tracks");
        bink::Frame frame;
        check(movie.decode(0, frame) == bink::Error::none, "joined frame 0");
        check(frame.sound.size() == 1 && frame.sound[0].channels == 1, "joined frame 0 is mono");
        check(movie.decode(240, frame) == bink::Error::none, "joined frame 240");
    }
    return failures == 0 ? 0 : 1;
}
