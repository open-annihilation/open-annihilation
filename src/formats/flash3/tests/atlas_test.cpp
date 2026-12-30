// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The install's Atlas movies and the converted pages. Sizes, frame counts and
// the pinned pixels are the movies' own. The notes and the places are the
// pages the conversion writes. The install itself is not modified.

#include "oa/formats/flash3/atlas.hpp"
#include "oa/formats/flash3.hpp"
#include "oa/formats/jpeg.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <chrono>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string read_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::vector<uint8_t> read_bytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>(
        std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()
    );
}

uint16_t read_u16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

uint32_t read_u32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
}

/// The first JPEG in a movie, with the movie's JPEG tables joined on, the way
/// a Flash picture is stored.
std::vector<uint8_t> stitched_jpeg(const std::vector<uint8_t>& movie) {
    if (movie.size() < 8)
        return {};
    const uint8_t* p = movie.data();
    const uint8_t* end = p + movie.size();
    auto rect_bits = [&](const uint8_t*& cursor) {
        const int n = cursor[0] >> 3;
        const int bytes = (5 + n * 4 + 7) / 8;
        cursor += bytes;
    };
    p += 8;
    if (p >= end)
        return {};
    rect_bits(p);
    p += 4;
    std::vector<uint8_t> tables;
    std::vector<uint8_t> image;
    while (p + 2 <= end) {
        const uint16_t code = read_u16(p);
        p += 2;
        const int type = code >> 6;
        uint32_t length = code & 0x3f;
        if (length == 0x3f) {
            if (p + 4 > end)
                break;
            length = read_u32(p);
            p += 4;
        }
        if (p + length > end)
            break;
        if (type == 8)
            tables.assign(p, p + length);
        if (type == 6 && length >= 2 && image.empty())
            image.assign(p + 2, p + length);
        if (type == 0)
            break;
        p += length;
    }
    if (tables.size() >= 2 && tables[tables.size() - 2] == 0xff && tables.back() == 0xd9)
        tables.resize(tables.size() - 2);
    size_t drop = 0;
    if (image.size() >= 4 && image[0] == 0xff && image[1] == 0xd8 && image[2] == 0xff &&
        image[3] == 0xd9)
        drop = 4;
    else if (image.size() >= 2 && image[0] == 0xff && image[1] == 0xd8)
        drop = 2;
    tables.insert(tables.end(), image.begin() + static_cast<std::ptrdiff_t>(drop), image.end());
    return tables;
}

const uint8_t* pixel(const oa::formats::flash3::Still& still, int x, int y) {
    return still.rgb.data() +
           (static_cast<size_t>(y) * static_cast<size_t>(still.width) + static_cast<size_t>(x)) * 3;
}

void expect_pixel(const oa::formats::flash3::Still& still, int x, int y, int r, int g, int b) {
    const uint8_t* sample = pixel(still, x, y);
    if (sample[0] != r || sample[1] != g || sample[2] != b) {
        std::fprintf(
            stderr,
            "pixel %d,%d is %u,%u,%u expected %d,%d,%d\n",
            x,
            y,
            sample[0],
            sample[1],
            sample[2],
            r,
            g,
            b
        );
    }
    OA_CHECK(sample[0] == r && sample[1] == g && sample[2] == b);
}

void test_movies(const fs::path& atlas) {
    const oa::formats::flash3::Still aramov =
        oa::formats::flash3::draw_last_frame(read_bytes(atlas / "flash" / "aramov.swf"));
    OA_CHECK(aramov.ok);
    OA_CHECK(aramov.width == 457);
    OA_CHECK(aramov.height == 280);
    OA_CHECK(aramov.frames == 250);
    OA_CHECK(aramov.rate == 12 * 256);
    expect_pixel(aramov, 10, 10, 32, 64, 50);
    int painted = 0;
    for (size_t i = 0; i + 2 < aramov.rgb.size(); i += 3) {
        if (aramov.rgb[i] != 32 || aramov.rgb[i + 1] != 64 || aramov.rgb[i + 2] != 50)
            ++painted;
    }
    if (painted < 40000)
        std::fprintf(stderr, "aramov painted %d pixels\n", painted);
    OA_CHECK(painted > 40000);

    const oa::formats::flash3::Still tar =
        oa::formats::flash3::draw_last_frame(read_bytes(atlas / "flash" / "taratlas.swf"));
    OA_CHECK(tar.ok);
    OA_CHECK(tar.width == 228);
    OA_CHECK(tar.height == 229);
    OA_CHECK(tar.frames == 1);
    expect_pixel(tar, 200, 80, 255, 0, 0);
    const std::vector<uint8_t> movie = read_bytes(atlas / "flash" / "taratlas.swf");
    const oa::formats::jpeg::Decoded map = oa::formats::jpeg::decode(stitched_jpeg(movie));
    OA_CHECK(map.error == oa::formats::jpeg::Error::none);
    OA_CHECK(map.picture.width == 228 && map.picture.height == 229);
    if (map.error == oa::formats::jpeg::Error::none) {
        const uint8_t* jpg = map.picture.pixels.data() +
                             static_cast<size_t>(40) * map.picture.bytes_per_row + 10 * 3;
        const uint8_t* drawn = pixel(tar, 10, 40);
        if (drawn[0] != jpg[0] || drawn[1] != jpg[1] || drawn[2] != jpg[2]) {
            std::fprintf(
                stderr,
                "map pixel %u,%u,%u jpeg %u,%u,%u\n",
                drawn[0],
                drawn[1],
                drawn[2],
                jpg[0],
                jpg[1],
                jpg[2]
            );
        }
        OA_CHECK(drawn[0] == jpg[0] && drawn[1] == jpg[1] && drawn[2] == jpg[2]);
    }
    bool entry = false;
    bool plain = false;
    for (const oa::formats::flash3::Link& link : tar.links) {
        if (link.url.find('\\') != std::string::npos)
            std::fprintf(stderr, "backslash in %s\n", link.url.c_str());
        OA_CHECK(link.url.find('\\') == std::string::npos);
        if (link.url == "tarfeatures/entry2.html")
            entry = true;
        if (link.url == "tarfeatures/default.html")
            plain = true;
    }
    OA_CHECK(entry);
    OA_CHECK(plain);
    OA_CHECK(tar.links.size() >= 4);
}

bool contains_class_or_movie(const fs::path& root) {
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file())
            continue;
        std::string ext = entry.path().extension().string();
        for (char& ch : ext)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (ext == ".class" || ext == ".swf")
            return true;
    }
    return false;
}

void test_pages(const fs::path& atlas) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path dest = fs::temp_directory_path() / ("oa-atlas-pages-" + std::to_string(nonce));
    std::error_code error;
    fs::remove_all(dest, error);
    const oa::formats::atlas::Prepared first = oa::formats::atlas::prepare(atlas, dest);
    if (!first.ok)
        std::fprintf(stderr, "prepare: %s\n", first.problem.c_str());
    OA_CHECK(first.ok);
    OA_CHECK(first.rewritten);
    // The pages' path has its links followed: macOS's temporary folder is behind one.
    OA_CHECK(first.index == fs::weakly_canonical(dest) / "index.html");
    const oa::formats::atlas::Prepared second = oa::formats::atlas::prepare(atlas, dest);
    OA_CHECK(second.ok);
    OA_CHECK(!second.rewritten);

    const std::string index = read_text(dest / "index.html");
    OA_CHECK(index.find("aramon.html") != std::string::npos);
    OA_CHECK(index.find("autoflash.html") == std::string::npos);
    OA_CHECK(index.find("manflash.html") == std::string::npos);
    OA_CHECK(!fs::exists(dest / "autoflash.html"));
    OA_CHECK(!fs::exists(dest / "manflash.html"));
    OA_CHECK(!contains_class_or_movie(dest));
    OA_CHECK(fs::file_size(atlas / "erthfile" / "applet" / "JDScrollingImagemap.class") == 5953);

    const std::string ara = read_text(dest / "aramain.html");
    OA_CHECK(ara.find("about 21 seconds") != std::string::npos);
    OA_CHECK(ara.find("Flash no longer runs; this is its last frame.") != std::string::npos);
    OA_CHECK(ara.find("flash/aramov.png") != std::string::npos);
    OA_CHECK(ara.find(".swf") == std::string::npos);
    OA_CHECK(fs::is_regular_file(dest / "flash" / "aramov.png"));

    const std::string map = read_text(dest / "tarmap.html");
    OA_CHECK(map.find("tarfeatures/entry2.html") != std::string::npos);
    OA_CHECK(
        map.find("This was a Flash movie of one frame. Its places still link.") != std::string::npos
    );
    OA_CHECK(map.find('\\') == std::string::npos);

    const std::string applet = read_text(dest / "erthfile" / "applet" / "ara_appl.html");
    OA_CHECK(applet.find("107,535,166,584") != std::string::npos);
    OA_CHECK(applet.find("features/gwillion.html") != std::string::npos);
    OA_CHECK(
        applet.find(
            "This map was a Java applet that scrolled; it scrolls here as a plain "
            "picture, and its places still link."
        ) != std::string::npos
    );
    OA_CHECK(applet.find(".class") == std::string::npos);
    OA_CHECK(index.find("<script") == std::string::npos);
    OA_CHECK(index.find("<SCRIPT") == std::string::npos);
    fs::remove_all(dest, error);
}

void write_text(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}

/// The managed copy is `<root>/Kingdoms/atlas`. The destination is the one
/// the application uses, a `kingdoms-atlas` folder beside that tree. The
/// copy's files stay as they were, including when the destination is spelled
/// `Kingdoms/Atlas`.
void test_managed_copy() {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("oa-atlas-copy-" + std::to_string(nonce));
    std::error_code error;
    fs::remove_all(root, error);
    const fs::path player = root / "Open Annihilation";
    const fs::path atlas = player / "Kingdoms" / "atlas";
    const std::string page = "<html><script>swap()</script><a href=\"aramon.html\">A</a></html>";
    write_text(atlas / "index.html", page);
    write_text(atlas / "keep.txt", "install-atlas");
    write_text(player / "Kingdoms" / "saved.txt", "install-copy");

    const fs::path data = root / "Application Support";
    const fs::path destination = oa::formats::atlas::pages_folder(data);
    OA_CHECK(destination == data / "kingdoms-atlas");
    const oa::formats::atlas::Prepared prepared = oa::formats::atlas::prepare(atlas, destination);
    if (!prepared.ok)
        std::fprintf(stderr, "managed prepare: %s\n", prepared.problem.c_str());
    OA_CHECK(prepared.ok);
    OA_CHECK(prepared.rewritten);
    OA_CHECK(read_text(atlas / "keep.txt") == "install-atlas");
    OA_CHECK(read_text(atlas / "index.html") == page);
    OA_CHECK(read_text(player / "Kingdoms" / "saved.txt") == "install-copy");
    OA_CHECK(!fs::exists(atlas / "oa-atlas-stamp.txt"));
    OA_CHECK(fs::is_regular_file(destination / "index.html"));
    OA_CHECK(read_text(destination / "index.html").find("<script") == std::string::npos);
    int kingdoms_entries = 0;
    bool saw_atlas = false;
    bool saw_saved = false;
    for (const fs::directory_entry& entry : fs::directory_iterator(player / "Kingdoms")) {
        ++kingdoms_entries;
        if (entry.path().filename() == "atlas")
            saw_atlas = true;
        if (entry.path().filename() == "saved.txt")
            saw_saved = true;
    }
    OA_CHECK(saw_atlas);
    OA_CHECK(saw_saved);
    OA_CHECK(kingdoms_entries == 2);

    const oa::formats::atlas::Prepared collided =
        oa::formats::atlas::prepare(atlas, player / "Kingdoms" / "Atlas");
    OA_CHECK(!collided.ok);
    OA_CHECK(!collided.problem.empty());
    OA_CHECK(read_text(atlas / "keep.txt") == "install-atlas");
    OA_CHECK(read_text(atlas / "index.html") == page);
    kingdoms_entries = 0;
    for (auto counted = fs::directory_iterator(player / "Kingdoms");
         counted != fs::directory_iterator();
         ++counted)
        ++kingdoms_entries;
    OA_CHECK(kingdoms_entries == 2);

    const oa::formats::atlas::Prepared itself = oa::formats::atlas::prepare(atlas, atlas);
    OA_CHECK(!itself.ok);
    OA_CHECK(read_text(atlas / "keep.txt") == "install-atlas");

    const fs::path occupied = root / "occupied";
    write_text(occupied / "precious.txt", "mine");
    const oa::formats::atlas::Prepared blocked = oa::formats::atlas::prepare(atlas, occupied);
    OA_CHECK(!blocked.ok);
    OA_CHECK(!blocked.problem.empty());
    OA_CHECK(read_text(occupied / "precious.txt") == "mine");
    OA_CHECK(!fs::exists(occupied / "index.html"));
    OA_CHECK(!fs::exists(occupied / "oa-atlas-stamp.txt"));

    write_text(atlas / "keep.txt", "install-atlas-2");
    const oa::formats::atlas::Prepared again = oa::formats::atlas::prepare(atlas, destination);
    OA_CHECK(again.ok);
    OA_CHECK(again.rewritten);
    OA_CHECK(read_text(atlas / "keep.txt") == "install-atlas-2");
    OA_CHECK(fs::is_regular_file(destination / "oa-atlas-stamp.txt"));
    fs::remove_all(root, error);
}

/// A language pack's files take the place of the install's in the copy, and the pages are made
/// again when they come, change or go.
void test_replacements() {
    using oa::formats::atlas::Replacement;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("oa-atlas-pack-" + std::to_string(nonce));
    const fs::path atlas = root / "atlas";
    const fs::path pack = root / "pack";
    write_text(atlas / "index.html", "<html><body>Aramon</body></html>");
    write_text(atlas / "Pages" / "Veruna.html", "<html><body>Veruna</body></html>");
    write_text(
        pack / "index.html", "<html><body>\u0410\u0440\u0430\u043c\u043e\u043d</body></html>"
    );
    write_text(pack / "none.html", "<html>never</html>");
    const fs::path pages = root / "pages";
    const Replacement replaced[] = {
        {"Index.HTML", pack / "index.html"}, {"none.html", pack / "none.html"}
    };

    OA_CHECK(oa::formats::atlas::prepare(atlas, pages).rewritten);
    OA_CHECK(read_text(pages / "index.html").find("Aramon") != std::string::npos);
    OA_CHECK(oa::formats::atlas::prepare(atlas, pages, replaced).rewritten);
    const std::string shown = read_text(pages / "index.html");
    OA_CHECK(shown.starts_with("\xEF\xBB\xBF"));
    OA_CHECK(shown.find("\u0410\u0440\u0430\u043c\u043e\u043d") != std::string::npos);
    const std::string kept = read_text(pages / "Pages" / "Veruna.html");
    OA_CHECK(kept.find("Veruna") != std::string::npos && !kept.starts_with("\xEF\xBB\xBF"));
    OA_CHECK(!fs::exists(pages / "none.html"));
    OA_CHECK(!oa::formats::atlas::prepare(atlas, pages, replaced).rewritten);

    write_text(
        pack / "index.html", "<html><body>\u0412\u0435\u0440\u0443\u043d\u0430!</body></html>"
    );
    OA_CHECK(oa::formats::atlas::prepare(atlas, pages, replaced).rewritten);
    OA_CHECK(oa::formats::atlas::prepare(atlas, pages).rewritten);
    OA_CHECK(read_text(pages / "index.html").find("Aramon") != std::string::npos);
    std::error_code error;
    fs::remove_all(root, error);
}

} // namespace

int main() {
    const fs::path install = oa::test::require_kingdoms_game_directory("the Atlas of Darien");
    const fs::path atlas = install / "atlas";
    test_movies(atlas);
    test_pages(atlas);
    test_managed_copy();
    test_replacements();
    return oa::test::check_exit_status();
}
