// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Parser, layout, hit-test and painting behaviour of the markup renderer.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <zlib.h>

#include "../src/internal.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/formats/png.hpp"
#include "oa/present/pcx.hpp"
#include "test_support.hpp"

using namespace html_test;

namespace {

constexpr int32_t k_space = 4;
constexpr uint8_t k_text_grey = 0xe6; // default COLORREF on the grey palette

struct MemoryFiles {
    std::map<std::string, std::vector<uint8_t>> files;
};

bool read_memory(void* user, const char* path, std::vector<uint8_t>* out) {
    auto* files = static_cast<MemoryFiles*>(user);
    const auto it = files->files.find(path);
    if (it == files->files.end())
        return false;
    *out = it->second;
    return true;
}

struct Fixture {
    FixedBackend backend;
    MemoryFiles files;
    Document doc;

    explicit Fixture(int32_t width) {
        Environment env{};
        env.text = fixed_backend(&backend);
        env.files = FileReader{&files, read_memory};
        env.palette = grey_palette();
        document_init(doc, env);
        document_set_width(doc, width);
    }
};

std::string text_of(const Document& doc, int32_t index) {
    return doc.texts[static_cast<std::size_t>(index)].text;
}

uint8_t pixel(const Document& doc, int32_t x, int32_t y) {
    const Surface* s = document_surface(doc);
    return s->pixels[y * s->pitch + x];
}

void put_be32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v >> 24));
    out.push_back(static_cast<uint8_t>(v >> 16));
    out.push_back(static_cast<uint8_t>(v >> 8));
    out.push_back(static_cast<uint8_t>(v));
}

void put_chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& body) {
    put_be32(out, static_cast<uint32_t>(body.size()));
    std::vector<uint8_t> typed(type, type + 4);
    typed.insert(typed.end(), body.begin(), body.end());
    out.insert(out.end(), typed.begin(), typed.end());
    put_be32(out, static_cast<uint32_t>(crc32(0, typed.data(), static_cast<uInt>(typed.size()))));
}

// Builds a non-interlaced PNG from already filtered scanlines.
std::vector<uint8_t> make_png(
    uint32_t width,
    uint32_t height,
    uint8_t depth,
    uint8_t color,
    const std::vector<uint8_t>& palette,
    const std::vector<uint8_t>& scanlines
) {
    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> ihdr;
    put_be32(ihdr, width);
    put_be32(ihdr, height);
    ihdr.insert(ihdr.end(), {depth, color, 0, 0, 0});
    put_chunk(out, "IHDR", ihdr);
    if (!palette.empty())
        put_chunk(out, "PLTE", palette);
    uLongf size = compressBound(static_cast<uLong>(scanlines.size()));
    std::vector<uint8_t> packed(size);
    compress(packed.data(), &size, scanlines.data(), static_cast<uLong>(scanlines.size()));
    packed.resize(size);
    put_chunk(out, "IDAT", packed);
    put_chunk(out, "IEND", {});
    return out;
}

// 3x2 palette image; row 0 unfiltered, row 1 with the Sub filter.
std::vector<uint8_t> sample_png(bool black_first) {
    const std::vector<uint8_t> palette = {black_first ? uint8_t{0} : uint8_t{10}, 0, 0, 1, 2, 3};
    const std::vector<uint8_t> lines = {0, 20, 21, 22, 1, 30, 1, 1};
    return make_png(3, 2, 8, 3, palette, lines);
}

void test_key_matching() {
    CHECK(key_matches("B", "b>", 1));
    CHECK(!key_matches("B", "BR>", 1));
    CHECK(key_matches("BR", "br ", 2));
    CHECK(!key_matches("TD", "T", 2));
    CHECK(key_matches("TABLE", "table\n", 5));
    CHECK(is_alnum('z') && is_alnum('7') && !is_alnum('_') && !is_alnum('>'));
}

void test_entities() {
    auto decode = [](const char* input) {
        std::vector<char> buffer(input, input + std::strlen(input));
        buffer.resize(buffer.size() + 8, '\0');
        decode_entities(buffer.data());
        return std::string(buffer.data());
    };
    CHECK(decode("a&amp;b") == "a&b");
    CHECK(decode("&lt;x&gt;") == "<x>");
    CHECK(decode("&nbsp;") == " ");
    CHECK(decode("&nbsp&nbsp;x") == "  x");
    CHECK(decode("&copyx") == "\xa9x");
    CHECK(decode("&reg;") == "\x99");
    CHECK(decode("&quot;x&QUOT;") == "\"x\"");
    CHECK(decode("&AMP;&Lt;&NBSP;") == "&< ");
    // One reference at each '&': what follows a name is kept.
    CHECK(decode("&regt;") == "\x99t;");
    // An '&' that starts no reference is kept, and so is what follows it.
    CHECK(decode("a&zb") == "a&zb");
    CHECK(decode("Q&A") == "Q&A");
    CHECK(decode("a&") == "a&");
    CHECK(decode("&;") == "&;");
    // Numeric references, decimal and hexadecimal, the ';' optional.
    CHECK(decode("&#65;&#x42;&#X43") == "ABC");
    CHECK(decode("&#169;") == "\xa9");
    CHECK(decode("&#160;") == " ");
    // Windows-1252 bytes: 128-159 name them, and a character the code page
    // holds is written as its byte.
    CHECK(decode("&#150;") == "\x96");
    CHECK(decode("&#8212;&#x2122;") == "\x97\x99");
    // Any other character is written as UTF-8.
    CHECK(decode("&#20013;") == "\xe4\xb8\xad");
    CHECK(decode("&#x1F642;") == "\xf0\x9f\x99\x82");
    // A control character is dropped.
    CHECK(decode("a&#0;&#9;&#13;b") == "ab");
    // What is not a character stays as written.
    CHECK(decode("&#;&#x;") == "&#;&#x;");
    CHECK(decode("&#x110000;") == "&#x110000;");
    CHECK(decode("&#xD800;") == "&#xD800;");
    CHECK(decode("&#12345678;") == "&#12345678;");
}

void test_decode_int() {
    CHECK(decode_int(" -12") == -12);
    CHECK(decode_int("+4") == 4);
    CHECK(decode_int("12px") == 12);
    CHECK(decode_int("") == 0);
}

void test_attributes() {
    char tag[] = "FONT SIZE=\"+2\" COLOR=FF0000 FACE='A\\'B'>rest";
    char* cursor = tag;
    AttributeSlot slots[3] = {{"COLOR", nullptr, 0}, {"FACE", nullptr, 0}, {"SIZE", nullptr, 0}};
    scan_attributes(&cursor, slots, 3);
    CHECK(slots[0].value != nullptr && std::string(slots[0].value) == "FF0000");
    CHECK(slots[1].value != nullptr && std::string(slots[1].value) == "A'B");
    CHECK(slots[2].value != nullptr && std::string(slots[2].value) == "+2" && slots[2].number == 2);
    CHECK(std::string(cursor) == "rest");

    char hashed[] = "FONT COLOR=#FF0000>";
    cursor = hashed;
    AttributeSlot color = {"COLOR", nullptr, 0};
    scan_attributes(&cursor, &color, 1);
    CHECK(color.value != nullptr && color.value[0] == '\0');

    // Unquoted values stop at the first character that is not alnum, + or -.
    char dotted[] = "IMG SRC=q.png>";
    cursor = dotted;
    AttributeSlot src = {"SRC", nullptr, 0};
    scan_attributes(&cursor, &src, 1);
    CHECK(src.value != nullptr && std::string(src.value) == "q");
}

void test_runs_and_body() {
    Fixture f(100);
    CHECK(document_load(f.doc, "hidden <BODY>ab<B>cd</B> ef&amp;g</BODY> tail"));
    const Flow& root = f.doc.flows[0];
    CHECK(root.items.size() == 2);
    CHECK(f.doc.texts.size() == 3);
    CHECK(text_of(f.doc, 0) == "ab" && text_of(f.doc, 1) == "cd" && text_of(f.doc, 2) == "ef&g");
    CHECK(root.items[0].kind == NodeKind::text && root.items[0].index == 0);
    CHECK(f.doc.texts[0].head.next.kind == NodeKind::text && f.doc.texts[0].head.next.index == 1);
    CHECK(f.doc.fonts[static_cast<std::size_t>(f.doc.texts[1].font)].weight == k_weight_bold);
    CHECK(f.doc.fonts[static_cast<std::size_t>(f.doc.texts[2].font)].weight == k_weight_normal);
}

// Spaces, tabs, line feeds, form feeds and carriage returns separate words
// and make none; a page saved with CR LF line ends reads as one saved with LF.
void test_whitespace() {
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY>\r\n\r\nab\r\n\t\f cd\r\n&nbsp;<BR>\r\n</BODY>\r\n"));
    const Flow& root = f.doc.flows[0];
    CHECK(f.doc.texts.size() == 3);
    CHECK(text_of(f.doc, 0) == "ab" && text_of(f.doc, 1) == "cd" && text_of(f.doc, 2) == " ");
    CHECK(root.items.size() == 4 && root.items[3].kind == NodeKind::line_break);

    Fixture lf(100);
    CHECK(document_load(lf.doc, "<BODY>\nab\ncd\n&nbsp;<BR>\n</BODY>\n"));
    CHECK(document_height(f.doc) == document_height(lf.doc));
    CHECK(f.doc.texts[1].head.x == lf.doc.texts[1].head.x);
    CHECK(f.doc.texts[2].head.y == lf.doc.texts[2].head.y);

    // A carriage return inside a tag separates its attributes.
    Fixture tag(100);
    CHECK(document_load(tag.doc, "<BODY><FONT\r\nSIZE=\"+2\"\r\nCOLOR=\"FF0000\">a</FONT></BODY>"));
    CHECK(tag.doc.texts.size() == 1);
    const MarkupFont& font = tag.doc.fonts[static_cast<std::size_t>(tag.doc.texts[0].font)];
    CHECK(font.height == -16 && font.colorref == 0x000000ffu);
}

void test_breaks() {
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY>a<BR>b<P>c</P></BODY>"));
    const Flow& root = f.doc.flows[0];
    CHECK(root.items.size() == 6);
    CHECK(
        root.items[1].kind == NodeKind::line_break && root.items[3].kind == NodeKind::line_break &&
        root.items[4].kind == NodeKind::line_break
    );
    CHECK(document_height(f.doc) == 44);
    CHECK(f.doc.texts[2].head.y == 47);
}

void test_fonts() {
    Fixture f(200);
    CHECK(document_load(
        f.doc,
        "<BODY><FONT SIZE=+2>a</FONT><FONT SIZE=3 COLOR=\"FF8000\">b</FONT>"
        "<FONT SIZE=-1 FACE=Courier>c</FONT><H1>x</H1><H2>y</H2><H3>z</H3></BODY>"
    ));
    auto font = [&](int32_t text) {
        return f.doc.fonts[static_cast<std::size_t>(f.doc.texts[text].font)];
    };
    CHECK(font(0).height == -16);
    CHECK(font(1).height == -12 && font(1).colorref == 0x000080ffu);
    CHECK(font(2).height == -10 && std::string(font(2).face) == "Courier");
    CHECK(font(3).height == -17 && font(3).weight == k_weight_bold && !font(3).italic);
    CHECK(font(4).height == -15 && font(4).weight == k_weight_normal && font(4).italic);
    CHECK(font(5).height == -13 && font(5).weight == k_weight_bold);
    CHECK(
        std::string(font(0).face) == k_default_face && font(0).colorref == k_default_text_colorref
    );
}

void test_close_tags() {
    Fixture f(100);
    // </BODY> inside B rewinds so BODY closes; the tail is outside BODY.
    CHECK(document_load(f.doc, "<BODY><B>x</BODY> y"));
    CHECK(f.doc.texts.size() == 1 && text_of(f.doc, 0) == "x");
    // Unknown tags are skipped without breaking the run.
    CHECK(document_load(f.doc, "<BODY>a<SPAN>b</SPAN> c</BODY>"));
    CHECK(f.doc.flows[0].items.size() == 2 && f.doc.texts[0].head.next.index == 1);
    // U underlines its content, which joins the run like B and I.
    CHECK(document_load(f.doc, "<BODY>a<U>b</U> c</BODY>"));
    CHECK(f.doc.flows[0].items.size() == 2 && f.doc.texts[0].head.next.index == 1);
    CHECK(!f.doc.fonts[static_cast<std::size_t>(f.doc.texts[0].font)].underline);
    CHECK(f.doc.fonts[static_cast<std::size_t>(f.doc.texts[1].font)].underline);
    CHECK(!f.doc.fonts[static_cast<std::size_t>(f.doc.texts[2].font)].underline);
    // A close tag of an element that is not open, such as </IMG>, is dropped.
    CHECK(document_load(f.doc, "<BODY>a</IMG> b</BODY>"));
    CHECK(f.doc.texts.size() == 2 && text_of(f.doc, 1) == "b");
    // TD outside a table stops the parse.
    CHECK(!document_load(f.doc, "<BODY><TD>a</TD></BODY>"));
}

void test_line_layout() {
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY>ab cd</BODY>"));
    CHECK(document_height(f.doc) == 14);
    CHECK(f.doc.texts[0].head.x == 0 && f.doc.texts[0].head.y == 17);
    CHECK(f.doc.texts[1].head.x == 12 + k_space && f.doc.texts[1].head.y == 17);

    Fixture narrow(20);
    CHECK(document_load(narrow.doc, "<BODY>ab cd</BODY>"));
    CHECK(document_height(narrow.doc) == 28);
    CHECK(narrow.doc.texts[1].head.x == 0 && narrow.doc.texts[1].head.y == 31);

    Fixture margins(100);
    CHECK(document_load(margins.doc, "<BODY TOPMARGIN=5 LEFTMARGIN=7>ab</BODY>"));
    CHECK(document_height(margins.doc) == 14 + 10);
    CHECK(margins.doc.texts[0].head.x == 7 && margins.doc.texts[0].head.y == 22);
}

// Chinese and Japanese have no spaces. Where a page asks for it a row breaks between
// their characters, with no space there, and never before a full stop.
void test_unspaced_rows() {
    constexpr char page[] = "<BODY>ab \u63d0\u4f9b\u7684<B>\u5bc6</B>\u3002 cd</BODY>";
    Fixture whole(100);
    CHECK(document_load(whole.doc, page));
    CHECK(whole.doc.flows[0].items.size() == 3);

    Fixture f(100);
    f.doc.env.unspaced_rows = true;
    CHECK(document_load(f.doc, page));
    const auto& items = f.doc.flows[0].items;
    CHECK(items.size() == 6);
    if (items.size() != 6)
        return;
    document_height(f.doc);
    const auto placed = [&](std::size_t item, const char* text, int32_t x, int32_t y) {
        const NodeHeader& head = f.doc.texts[static_cast<std::size_t>(items[item].index)].head;
        CHECK(text_of(f.doc, items[item].index) == text);
        CHECK(head.x == x && head.y == y);
    };
    // Each byte of the fixed font is six pixels wide.
    placed(0, "ab", 0, 17);
    placed(1, "\u63d0", 12 + k_space, 17);
    placed(2, "\u4f9b", 30 + k_space, 17);
    placed(3, "\u7684", 48 + k_space, 17);
    placed(4, "\u5bc6", 0, 31);
    const NodeRef stop = f.doc.texts[static_cast<std::size_t>(items[4].index)].head.next;
    CHECK(stop.kind == NodeKind::text && text_of(f.doc, stop.index) == "\u3002");
    CHECK(f.doc.texts[static_cast<std::size_t>(stop.index)].head.x == 19);
    placed(5, "cd", 37 + k_space, 31);

    // Words between spaces stay as they are.
    CHECK(document_load(f.doc, "<BODY>ab<B>cd</B> \uc870\uc120 ef</BODY>"));
    CHECK(f.doc.flows[0].items.size() == 3 && f.doc.pieces.empty());
}

void test_center_and_align() {
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY><CENTER>ab</CENTER></BODY>"));
    CHECK(document_height(f.doc) == 20);
    CHECK(f.doc.tables.size() == 1 && f.doc.tables[0].column_widths[0] == 100);
    CHECK(f.doc.texts[0].head.x == (100 - (12 + k_space)) / 2 && f.doc.texts[0].head.y == 19);

    Fixture right(100);
    CHECK(document_load(right.doc, "<BODY><TABLE><TR><TD ALIGN=RIGHT>ab</TD></TR></TABLE></BODY>"));
    document_height(right.doc);
    CHECK(right.doc.texts[0].head.x == 100 - (12 + k_space));
}

void test_table_layout() {
    Fixture f(100);
    CHECK(document_load(
        f.doc,
        "<BODY><TABLE><TR><TD WIDTH=30>ab</TD><TD>cd</TD></TR>"
        "<TR><TD>e</TD><TD BGCOLOR=\"00FF00\">f</TD></TR></TABLE></BODY>"
    ));
    const Table& table = f.doc.tables[0];
    CHECK(table.rows == 2 && table.columns == 2 && table.cells.size() == 4);
    CHECK(
        table.column_widths.size() == 2 && table.column_widths[0] == 30 &&
        table.column_widths[1] == 69
    );
    // TD BGCOLOR reads hex letters as 'A' = 0.
    CHECK(f.doc.cells[3].has_background && f.doc.cells[3].background_rgb == 0x005500u);
    CHECK(document_height(f.doc) == 39);
    CHECK(f.doc.tables[0].row_heights[0] == 18 && f.doc.tables[0].row_heights[1] == 18);
    CHECK(f.doc.texts[0].head.x == 0 && f.doc.texts[0].head.y == 19);
    CHECK(f.doc.texts[1].head.x == 31 && f.doc.texts[1].head.y == 19);
    CHECK(f.doc.texts[2].head.x == 0 && f.doc.texts[2].head.y == 38);
    CHECK(f.doc.texts[3].head.x == 31 && f.doc.texts[3].head.y == 38);
}

void test_links() {
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY><A HREF=\"x.htm\">go</A> no</BODY>"));
    document_height(f.doc);
    const char* hit = document_link_at(f.doc, 5, 10);
    CHECK(hit != nullptr && std::string(hit) == "x.htm");
    CHECK(document_link_at(f.doc, 20, 10) == nullptr);
    CHECK(document_link_at(f.doc, 5, 20) == nullptr);
    CHECK(f.doc.fonts[static_cast<std::size_t>(f.doc.texts[0].font)].underline);
    CHECK(std::string(f.doc.texts[1].head.href) == "");

    Fixture cell(100);
    CHECK(document_load(
        cell.doc, "<BODY><TABLE><TR><TD><A HREF='t.htm'>ln</A></TD></TR></TABLE></BODY>"
    ));
    CHECK(document_height(cell.doc) == 20);
    const char* nested = document_link_at(cell.doc, 3, 10);
    CHECK(nested != nullptr && std::string(nested) == "t.htm");
    CHECK(document_link_at(cell.doc, 50, 10) == nullptr);
}

void test_paint() {
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY>ab cd</BODY>"));
    CHECK(document_paint(f.doc));
    const Surface* s = document_surface(f.doc);
    CHECK(s != nullptr && s->width == 100 && s->height == 14 && s->pitch == 100);
    CHECK(f.backend.calls.size() == 2);
    CHECK(
        f.backend.calls[0].text == "ab" && f.backend.calls[0].x == 0 && f.backend.calls[0].y == 2
    );
    CHECK(f.backend.calls[1].x == 16 && f.backend.calls[1].color == k_text_grey);
    CHECK(pixel(f.doc, 0, 2) == k_text_grey && pixel(f.doc, 13, 2) == k_canvas_clear_index);
    CHECK(pixel(f.doc, 0, 1) == k_canvas_clear_index && pixel(f.doc, 16, 13) == k_text_grey);

    Fixture odd(10);
    CHECK(document_load(odd.doc, "<BODY>a</BODY>"));
    document_paint(odd.doc);
    CHECK(document_surface(odd.doc)->pitch == 12);

    Fixture bg(40);
    CHECK(
        document_load(bg.doc, "<BODY><TABLE><TR><TD BGCOLOR=\"404040\"> </TD></TR></TABLE></BODY>")
    );
    document_paint(bg.doc);
    CHECK(pixel(bg.doc, 5, 2) == 0x40);
}

struct NoticeLog {
    std::vector<std::string> titles;
    std::vector<std::string> texts;
};

void record_notice(void* user, const char* title, const char* text) {
    auto* log = static_cast<NoticeLog*>(user);
    log->titles.emplace_back(title);
    log->texts.emplace_back(text);
}

// Loads `png` as the only IMG of a fresh document, recording notices.
const Image& load_single_image(Fixture& f, const std::vector<uint8_t>& png, NoticeLog* log) {
    f.files.files["p.png"] = png;
    f.doc.env.notices = Notifier{log, record_notice};
    CHECK(document_load(f.doc, "<BODY><IMG SRC=\"p.png\"></BODY>"));
    CHECK(f.doc.images.size() == 1);
    return f.doc.images[0];
}

std::vector<uint8_t>
encode_png(const oa::formats::png::Header& header, const std::vector<uint8_t>& rows) {
    std::vector<uint8_t> file;
    CHECK(oa::formats::png::write(oa::formats::png::Image{header, {}, rows}, &file));
    return file;
}

void test_png_loading() {
    NoticeLog log;
    Fixture palette(40);
    const std::vector<uint8_t> indexed_png = sample_png(true);
    const Image& indexed = load_single_image(palette, indexed_png, &log);
    CHECK(indexed.loaded && indexed.raw_indices && indexed.row_bytes == 3);
    CHECK(indexed.source_width == 3 && indexed.source_height == 2 && indexed.width == 3);
    CHECK((indexed.pixels == std::vector<uint8_t>{20, 21, 22, 30, 31, 32}));
    CHECK(log.texts.empty());

    // Sub-byte samples are widened without scaling.
    Fixture bits(40);
    const std::vector<uint8_t> grey_png = make_png(8, 1, 1, 0, {}, {0, 0xb1});
    const Image& grey = load_single_image(bits, grey_png, &log);
    CHECK(grey.loaded && !grey.raw_indices);
    CHECK((grey.pixels == std::vector<uint8_t>{1, 0, 1, 1, 0, 0, 0, 1}));

    // 16-bit samples keep their high byte.
    Fixture deep(40);
    const std::vector<uint8_t> wide_png =
        encode_png({2, 1, 16, oa::formats::png::ColorType::grey}, {9, 1, 7, 2});
    const Image& wide = load_single_image(deep, wide_png, &log);
    CHECK(wide.loaded && wide.row_bytes == 2 && (wide.pixels == std::vector<uint8_t>{9, 7}));

    // RGB rows keep three bytes a pixel and draw their first bytes as
    // indices; the top row lands one line above the image's bottom edge.
    Fixture rgb(40);
    const std::vector<uint8_t> rgb_rows = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120};
    const std::vector<uint8_t> colour_png =
        encode_png({2, 2, 8, oa::formats::png::ColorType::rgb}, rgb_rows);
    const Image& colour = load_single_image(rgb, colour_png, &log);
    CHECK(colour.loaded && colour.row_bytes == 6 && colour.pixels == rgb_rows);
    document_paint(rgb.doc);
    const int32_t top = colour.head.y - 1;
    CHECK(pixel(rgb.doc, 0, top) == 0xff - 10 && pixel(rgb.doc, 1, top) == 0xff - 20);
    CHECK(pixel(rgb.doc, 2, top) == k_canvas_clear_index);

    // Larger than 256 on a side: the size is taken but nothing is decoded.
    Fixture large(40);
    const std::vector<uint8_t> big_png =
        encode_png({257, 1, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(257));
    const Image& big = load_single_image(large, big_png, &log);
    CHECK(!big.loaded && big.pixels.empty() && big.source_width == 257 && big.width == 257);
    CHECK(log.texts.empty());

    // A header CRC error stops before the size is known, with a notice.
    Fixture corrupt_header(40);
    auto corrupt = sample_png(true);
    corrupt[24] ^= 0xff;
    const Image& broken = load_single_image(corrupt_header, corrupt, &log);
    CHECK(!broken.loaded && broken.pixels.empty() && broken.source_width == 0);
    CHECK(log.titles.size() == 1 && log.titles[0] == k_png_notice_title);
    CHECK(log.texts.size() == 1 && log.texts[0] == "p.png: libpng warning: IHDR: CRC error\n");

    // Not a PNG: the loader fails without a notice.
    log = {};
    Fixture junk(40);
    junk.files.files["p.png"] = {1, 2, 3, 4};
    junk.doc.env.notices = Notifier{&log, record_notice};
    CHECK(document_load(junk.doc, "<BODY><IMG SRC=\"p.png\"></BODY>"));
    CHECK(!image_load_png(junk.doc, 0, "p.png", 0, 0, nullptr));
    CHECK(log.texts.empty());

    // Image data that stops early keeps the rows it held; the image stays
    // pending.
    oa::formats::png::Header strip{4, 4, 8, oa::formats::png::ColorType::grey};
    std::vector<uint8_t> strip_rows(16);
    for (std::size_t i = 0; i < strip_rows.size(); ++i)
        strip_rows[i] = static_cast<uint8_t>(i + 1);
    const auto whole = encode_png(strip, strip_rows);
    // Two rows, each a filter byte of 0 and four samples.
    std::vector<uint8_t> scanlines(2 * 5, 0);
    for (uint32_t row = 0; row < 2; ++row)
        std::copy(
            strip_rows.begin() + row * 4,
            strip_rows.begin() + row * 4 + 4,
            scanlines.begin() + row * 5 + 1
        );
    Fixture partial(40);
    const std::vector<uint8_t> half_png = make_png(4, 4, 8, 0, {}, scanlines);
    const Image& half = load_single_image(partial, half_png, &log);
    CHECK(!half.loaded && half.pixels.size() == 16);
    CHECK(half.pixels[7] == 8 && half.pixels[8] == 0);
    CHECK(
        (log.texts == std::vector<std::string>{"p.png: libpng warning: Not enough image data\n"})
    );
    std::vector<const char*> pending;
    CHECK(document_pending_images(partial.doc, &pending) && pending.size() == 1);

    // An error after the last row still counts the image as loaded.
    log = {};
    auto late = whole;
    const std::vector<uint8_t> iend(late.end() - 12, late.end());
    late.resize(late.size() - 12);
    put_chunk(late, "IDAT", {});
    late.insert(late.end(), iend.begin(), iend.end());
    Fixture after(40);
    const Image& done = load_single_image(after, late, &log);
    CHECK(done.loaded && done.pixels == strip_rows);
    CHECK(
        (log.texts == std::vector<std::string>{"p.png: libpng warning: Too many IDAT's found\n"})
    );

    // A file cut inside its only IDAT still gives its size and rows: the
    // reader stops at that chunk's header before the image data.
    log = {};
    auto cut = whole;
    cut.resize(cut.size() - 12 - 6);
    Fixture truncated(40);
    const Image& short_file = load_single_image(truncated, cut, &log);
    CHECK(short_file.source_width == 4 && short_file.width == 4 && short_file.height == 4);
    CHECK(!short_file.loaded && short_file.pixels.size() == 16);
    CHECK((log.texts == std::vector<std::string>{"p.png: libpng warning: Read Error\n"}));
    Fixture intact(40);
    load_single_image(intact, whole, &log);
    CHECK(document_height(truncated.doc) == document_height(intact.doc));

    // Without a file name the notice names an unknown error.
    log = {};
    Environment env{};
    env.notices = Notifier{&log, record_notice};
    png_decoder_error(env, nullptr, "Read Error");
    CHECK(
        (log.texts == std::vector<std::string>{"UNKNOWN (ERROR!): libpng warning: Read Error\n"})
    );
}

void test_images() {
    Fixture f(40);
    f.files.files["p.png"] = sample_png(true);
    f.files.files["q.png"] = sample_png(false);
    CHECK(document_load(
        f.doc,
        "<BODY><IMG SRC=\"p.png\"> <IMG SRC=\"q.png\">"
        "<IMG SRC=\"http://x/y.png\"></BODY>"
    ));
    CHECK(f.doc.images.size() == 2 && f.doc.images[0].loaded && f.doc.images[0].raw_indices);
    CHECK(!f.doc.images[1].raw_indices && f.doc.images[1].width == 3);
    std::vector<const char*> pending;
    CHECK(!document_pending_images(f.doc, &pending));
    // Images sit on the baseline and are copied bottom row first.
    CHECK(document_height(f.doc) == 4);
    document_paint(f.doc);
    CHECK(f.doc.images[0].head.y == 4);
    CHECK(pixel(f.doc, 0, 3) == 20 && pixel(f.doc, 2, 3) == 22);
    // No text was measured, so the stock space width is still 0.
    CHECK(f.doc.images[1].head.x == 3 && pixel(f.doc, 3, 3) == 0xff - 20);

    Fixture missing(40);
    missing.files.files["p.png"] = sample_png(true);
    CHECK(document_load(missing.doc, "<BODY><IMG WIDTH=8 HEIGHT=6 SRC=\"gone.png\"></BODY>"));
    CHECK(
        document_pending_images(missing.doc, &pending) && pending.size() == 1 &&
        std::string(pending[0]) == "gone.png"
    );
    CHECK(document_height(missing.doc) == 8);
    document_paint(missing.doc);
    // The placeholder paints its corners and interior from the shimmer ramp.
    CHECK(pixel(missing.doc, 0, 2) != k_canvas_clear_index);
    CHECK(pixel(missing.doc, 7, 7) != k_canvas_clear_index);
    CHECK(missing.doc.shimmer.frame == 1);
    document_reload_image(missing.doc, "gone.png", "p.png");
    CHECK(missing.doc.images[0].loaded && missing.doc.images[0].width == 8);
    CHECK(std::string(missing.doc.images[0].name) == "p.png");
    // A picture that was shown is not asked for again when a later reload
    // finds no file.
    document_reload_image(missing.doc, "p.png", "lost.png");
    CHECK(missing.doc.images[0].loaded && missing.doc.images[0].pixels.empty());
    CHECK(!document_pending_images(missing.doc, &pending));
}

// The pattern TA's 8-bit page has always drawn in a 7x5 box at frame 37.
void test_placeholder_pattern() {
    constexpr uint8_t k_expected[5][7] = {
        {59, 59, 60, 60, 59, 60, 69},
        {59, 60, 60, 60, 60, 60, 60},
        {61, 60, 59, 59, 60, 59, 59},
        {60, 60, 60, 60, 60, 60, 59},
        {105, 59, 59, 59, 59, 59, 95}
    };
    Fixture f(12);
    CHECK(
        document_load(f.doc, "<BODY LEFTMARGIN=2><IMG WIDTH=7 HEIGHT=5 SRC=\"gone.png\"></BODY>")
    );
    CHECK(document_height(f.doc) == 7);
    f.doc.shimmer.frame = 36;
    CHECK(document_paint(f.doc));
    for (int32_t y = 0; y < 7; ++y)
        for (int32_t x = 0; x < 12; ++x) {
            const bool inside = y >= 2 && x >= 2 && x < 9;
            CHECK(pixel(f.doc, x, y) == (inside ? k_expected[y - 2][x - 2] : k_canvas_clear_index));
        }
}

void test_shimmer_primitives() {
    uint32_t seed = 1;
    CHECK(shimmer_random(&seed) == 16807u);
    CHECK(shimmer_random(&seed) == 282475249u);
    CHECK(shimmer_random(&seed) == 1622650073u);
    // 16807 * 739806647 is 2^31 - 2 modulo 2^31 - 1, the largest value.
    seed = 739806647;
    CHECK(shimmer_random(&seed) == 0x7ffffffeu);
    const Palette grey = grey_palette();
    CHECK(ramp_palette_index(grey, 32, 32, 32) == 32);
    CHECK(ramp_palette_index(grey, 40, 40, 255) == 112);
    CHECK(ramp_palette_index(grey, 0, 0, 0) == 0x10);
}

void test_markup_palette() {
    Palette game = grey_palette();
    const Palette p = markup_palette(game);
    CHECK(p.entries[0].r == 0 && p.entries[255].r == 255 && p.entries[100].g == 100);
    CHECK(p.entries[1].g == 0xff && p.entries[1].r == 0 && p.entries[15].g == 0xff);
    CHECK(p.entries[9].r == 0xff && p.entries[9].g == 0 && p.entries[9].b == 0xff);
    CHECK(p.entries[240].g == 0xff && p.entries[254].g == 0xff && p.entries[16].r == 16);
}

void test_reload_keeps_width() {
    Fixture f(60);
    CHECK(document_load(f.doc, "<BODY>ab</BODY>"));
    document_paint(f.doc);
    CHECK(document_load(f.doc, "<BODY>cd ef</BODY>"));
    CHECK(document_surface(f.doc) == nullptr && f.doc.flows[0].width == 60);
    CHECK(f.doc.texts.size() == 2 && text_of(f.doc, 1) == "ef");
    CHECK(document_height(f.doc) == 14);
}

NodeRef first_item(const Document& doc, NodeKind kind) {
    for (const NodeRef& item : doc.flows[0].items)
        if (item.kind == kind)
            return item;
    return NodeRef{};
}

// Behaviour the break, image, table and cell nodes share with the base node:
// -1 for a missing raw extent, the raw height as the box height and the box
// height as the ascent.
void test_base_node_defaults() {
    namespace detail = oa::boneyards::html::detail;
    Fixture f(100);
    f.files.files["p.png"] = sample_png(true);
    CHECK(document_load(
        f.doc, "<BODY>ab<BR><IMG SRC=\"p.png\"><TABLE><TR><TD>c</TD></TR></TABLE></BODY>"
    ));
    const NodeRef line_break = first_item(f.doc, NodeKind::line_break);
    const NodeRef image = first_item(f.doc, NodeKind::image);
    const NodeRef table = first_item(f.doc, NodeKind::table);
    const NodeRef cell{NodeKind::cell, 0};
    CHECK(line_break.kind == NodeKind::line_break && image.kind == NodeKind::image);
    CHECK(table.kind == NodeKind::table && f.doc.cells.size() == 1);

    CHECK(detail::node_width_raw(f.doc, line_break) == -1);
    CHECK(node_width(f.doc, line_break) == -1);
    CHECK(node_height(f.doc, line_break) == 0);
    CHECK(detail::node_ascent(f.doc, line_break) == 0);

    CHECK(node_height(f.doc, image) == 2 && detail::node_ascent(f.doc, image) == 2);

    CHECK(detail::node_height_raw(f.doc, table) == -1);
    CHECK(detail::node_height_raw(f.doc, cell) == -1);
    const int32_t table_height = node_height(f.doc, table);
    const int32_t cell_height = node_height(f.doc, cell);
    CHECK(table_height > 0 && detail::node_ascent(f.doc, table) == table_height);
    CHECK(cell_height > 0 && detail::node_ascent(f.doc, cell) == cell_height);
}

// The flow's field accessors: width (flow_width), height (flow_height),
// insets (flow_pad_x/flow_pad_y, stored by BODY
// through flow_set_pad_x/flow_set_pad_y only when positive) and the
// innermost font (flow_current_font); a TR HEIGHT reaches its cells through
// cell_set_height.
// BODY BGCOLOR is accepted and does not paint the page. VALIGN is stored on
// the cell's flow; the lines stay at the top of a taller row.
void test_body_color_and_valign() {
    Fixture plain(80);
    CHECK(document_load(plain.doc, "<BODY>ab</BODY>"));
    document_paint(plain.doc);
    const int32_t plain_y = plain.doc.texts[0].head.y;

    Fixture colored(80);
    CHECK(document_load(colored.doc, "<BODY BGCOLOR=\"FF0000\">ab</BODY>"));
    document_paint(colored.doc);
    CHECK(colored.doc.texts[0].head.y == plain_y);
    CHECK(pixel(colored.doc, 0, 0) == k_canvas_clear_index);
    CHECK(pixel(colored.doc, 40, 6) == k_canvas_clear_index);
    CHECK(pixel(colored.doc, 0, 2) == k_text_grey);

    auto placed = [](const char* html, uint32_t* flags) {
        Fixture f(80);
        CHECK(document_load(f.doc, html));
        document_height(f.doc);
        const Cell& cell = f.doc.cells[0];
        *flags = f.doc.flows[static_cast<std::size_t>(cell.flow)].flags;
        return f.doc.texts[0].head.y - (cell.head.y - cell.height);
    };
    uint32_t top_flags = 0;
    uint32_t center_flags = 0;
    uint32_t bottom_flags = 0;
    const int32_t top =
        placed("<BODY><TABLE><TR HEIGHT=40><TD VALIGN=TOP>ab</TD></TR></TABLE></BODY>", &top_flags);
    const int32_t center = placed(
        "<BODY><TABLE><TR HEIGHT=40><TD VALIGN=center>ab</TD></TR></TABLE></BODY>", &center_flags
    );
    const int32_t bottom = placed(
        "<BODY><TABLE><TR HEIGHT=40><TD VALIGN=\"BOTTOM\">ab</TD></TR></TABLE></BODY>",
        &bottom_flags
    );
    CHECK(center == top && bottom == top);
    CHECK(top > 0 && top < 20);
    CHECK((top_flags & (k_flow_valign_center | k_flow_valign_bottom)) == 0);
    CHECK((center_flags & k_flow_valign_center) != 0);
    CHECK((center_flags & k_flow_valign_bottom) == 0);
    CHECK((bottom_flags & k_flow_valign_bottom) != 0);
    CHECK((bottom_flags & k_flow_valign_center) == 0);
}

void test_flow_fields() {
    namespace detail = oa::boneyards::html::detail;
    Fixture f(100);
    CHECK(document_load(f.doc, "<BODY TOPMARGIN=5 LEFTMARGIN=7>ab</BODY>"));
    const Flow& root = f.doc.flows[detail::k_root_flow];
    CHECK(detail::flow_width(root) == 100 && detail::flow_height(root) == -1);
    CHECK(detail::flow_pad_y(root) == 5 && detail::flow_pad_x(root) == 7);
    CHECK(document_height(f.doc) == 24 && detail::flow_height(root) == 24);
    CHECK(detail::flow_current_font(root) == f.doc.texts[0].font);

    Fixture ignored(100);
    CHECK(document_load(ignored.doc, "<BODY TOPMARGIN=0 LEFTMARGIN=-3>ab</BODY>"));
    const Flow& plain = ignored.doc.flows[detail::k_root_flow];
    CHECK(detail::flow_pad_y(plain) == 0 && detail::flow_pad_x(plain) == 0);

    Fixture fonts(100);
    CHECK(document_load(fonts.doc, "<BODY>a<B>b</B></BODY>"));
    CHECK(fonts.doc.texts[1].font != fonts.doc.texts[0].font);
    const Flow& styled = fonts.doc.flows[detail::k_root_flow];
    CHECK(detail::flow_current_font(styled) == fonts.doc.texts[0].font);

    Fixture rows(100);
    CHECK(document_load(rows.doc, "<BODY><TABLE><TR HEIGHT=30><TD>ab</TD></TR></TABLE></BODY>"));
    CHECK(rows.doc.cells.size() == 1 && rows.doc.cells[0].height == -1);
    document_height(rows.doc);
    CHECK(rows.doc.tables[0].row_heights[0] == 30 && rows.doc.cells[0].height == 30);
    detail::cell_set_height(rows.doc, 0, -1);
    CHECK(node_height(rows.doc, NodeRef{NodeKind::cell, 0}) == 18);
}

std::vector<uint8_t> sample_pcx(int32_t width, int32_t height, uint8_t value) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(width * height), value);
    uint8_t color_map[oa::present::pcx_color_map_size]{};
    for (int32_t i = 0; i < 256; ++i) {
        color_map[i * 3] = static_cast<uint8_t>(i);
        color_map[i * 3 + 1] = static_cast<uint8_t>(i / 2);
        color_map[i * 3 + 2] = static_cast<uint8_t>(255 - i);
    }
    oa::present::MemoryWriter writer;
    oa::present::ByteStream stream = oa::present::memory_writer_stream(writer);
    CHECK(
        oa::present::write_pcx_image(stream, pixels.data(), width, height, color_map) ==
        oa::present::PcxStatus::ok
    );
    return writer.bytes;
}

std::vector<uint8_t> sample_jpeg(uint32_t width, uint32_t height) {
    std::vector<uint8_t> rgb(static_cast<std::size_t>(width) * height * 3u, 0);
    for (std::size_t i = 0; i < rgb.size(); i += 3) {
        rgb[i] = 240;
        rgb[i + 1] = 120;
        rgb[i + 2] = 40;
    }
#ifdef _MSC_VER
    std::FILE* tmp{};
    CHECK(tmpfile_s(&tmp) == 0);
#else
    std::FILE* tmp = std::tmpfile();
#endif
    CHECK(tmp != nullptr);
    if (tmp == nullptr)
        return {};
    CHECK(oa::formats::jpeg::encode(tmp, rgb, width, height, 95));
    std::fseek(tmp, 0, SEEK_END);
    const long size = std::ftell(tmp);
    std::fseek(tmp, 0, SEEK_SET);
    std::vector<uint8_t> out(static_cast<std::size_t>(size));
    if (size > 0)
        CHECK(std::fread(out.data(), 1, out.size(), tmp) == out.size());
    std::fclose(tmp);
    return out;
}

// Under TA's default Environment::pictures, GAME_RENDER is skipped like any
// unknown tag, PCX IMGs are not decoded (PNG only), the side cap stays 256
// and no 16-bit surface is allocated.
void test_ta_defaults_unchanged() {
    Fixture f(120);
    CHECK(!f.doc.env.pictures.by_extension);
    CHECK(!f.doc.env.pictures.game_render);
    CHECK(f.doc.env.pictures.max_side == k_image_max_side);

    f.files.files["pic.pcx"] = sample_pcx(4, 3, 200);
    CHECK(document_load(
        f.doc,
        "<BODY>hi <GAME_RENDER TYPE=\"rank\" PARAM=\"-1\" WIDTH=11 HEIGHT=11>"
        "<IMG SRC=\"pic.pcx\"></BODY>"
    ));
    // GAME_RENDER is ignored under TA defaults; only the IMG node is created,
    // and the PNG-only loader rejects the PCX file.
    CHECK(f.doc.images.size() == 1);
    CHECK(!f.doc.images[0].game_picture);
    CHECK(!f.doc.images[0].loaded && f.doc.images[0].pixels.empty());
    CHECK(document_paint(f.doc));
    CHECK(document_surface(f.doc) != nullptr);
    CHECK(document_surface_16(f.doc) == nullptr);
}

// With Kingdoms picture rules enabled, GAME_RENDER goes through the 16-bit
// game image routines, GIFs copy 16-bit samples directly through env.gif with
// no palette search, PCX/JPEG/PNG decode into the 16-bit surface up to
// max_side, and missing readers invoke env.missing.
void test_kingdoms_16bit_drawer() {
    FixedBackend backend;
    MemoryFiles files;
    files.files["icon.gif"] = {'G', 'I', 'F', '8', '9', 'a'};
    files.files["tile.pcx"] = sample_pcx(3, 2, 160);
    files.files["photo.jpg"] = sample_jpeg(4, 2);
    files.files["big.png"] =
        encode_png({300, 2, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(600, 128));
    files.files["sprite.gaf"] = {1, 2, 3, 4};

    struct GifState {
        int32_t calls{};
        std::vector<uint16_t> samples{0x1111u, 0x2222u, 0x3333u, 0x4444u};
    } gif_state{};

    struct MissingState {
        std::vector<std::string> exts;
    } missing_state{};

    struct SupplierState {
        int32_t calls{};
        std::string last_kind;
        std::string last_param;
    } supplier_state{};

    Environment env{};
    env.text = fixed_backend(&backend);
    env.files = FileReader{&files, read_memory};
    env.palette = grey_palette();
    env.default_face = "TIMES NEW ROMAN";
    env.pictures.by_extension = true;
    env.pictures.game_render = true;
    env.pictures.max_side = 4096;
    env.gif.user = &gif_state;
    env.gif.read = [](void* user, const std::vector<uint8_t>&, GifPicture* out) {
        auto* s = static_cast<GifState*>(user);
        ++s->calls;
        out->width = 2;
        out->height = 2;
        out->row_pixels = 2;
        out->pixels = s->samples;
        out->loaded = true;
        return true;
    };
    env.missing.user = &missing_state;
    env.missing.fail = [](void* user, const char* ext) {
        static_cast<MissingState*>(user)->exts.emplace_back(ext);
    };

    struct FontState {
        int32_t binds{};
        int32_t selects{};
    } font_state{};

    env.font_device.user = &font_state;
    env.font_device.bind_font = [](void* user, const MarkupFont&) {
        ++static_cast<FontState*>(user)->binds;
        return 42u;
    };
    env.font_device.select_object = [](void* user, uint32_t) {
        ++static_cast<FontState*>(user)->selects;
        return 7u;
    };
    env.game_images.user = &supplier_state;
    env.game_images.fill = [](void* user,
                              const char* kind,
                              uint16_t* bitmap,
                              int32_t width,
                              int32_t height,
                              const char* param) {
        auto* s = static_cast<SupplierState*>(user);
        ++s->calls;
        s->last_kind = kind;
        s->last_param = param;
        for (int32_t i = 0; i < width * height; ++i)
            bitmap[i] = static_cast<uint16_t>(0x1000u + i);
    };

    Document doc;
    document_init(doc, env);
    document_set_width(doc, 320);
    CHECK(document_load(
        doc,
        "<BODY>"
        "<GAME_RENDER TYPE=\"rank\" PARAM=\"-1\" WIDTH=3 HEIGHT=2> "
        "<IMG SRC=\"icon.gif\"> "
        "<IMG SRC=\"tile.pcx\"> "
        "<IMG SRC=\"photo.jpg\"> "
        "<IMG SRC=\"big.png\"> "
        "<IMG SRC=\"sprite.gaf\">"
        "<BR>tail"
        "</BODY>"
    ));
    CHECK(std::string(doc.fonts[0].face) == "TIMES NEW ROMAN");
    CHECK(doc.images.size() == 6);
    // 0: GAME_RENDER prepared via html_construct_game_image + html_prepare_game_image
    CHECK(doc.images[0].game_picture && doc.images[0].loaded);
    CHECK(
        supplier_state.calls == 1 && supplier_state.last_kind == "rank" &&
        supplier_state.last_param == "-1"
    );
    // 1: GIF 16-bit samples stored directly with no palette conversion
    CHECK(gif_state.calls == 1 && doc.images[1].loaded);
    CHECK(doc.images[1].pixels_16 == gif_state.samples);
    CHECK(doc.images[1].pixels.empty());
    // 2: PCX loaded into 16-bit pixels; colour 160 in the file's colour map
    // is (160, 80, 95), which packs to RGB555 (20, 10, 11).
    CHECK(doc.images[2].loaded && doc.images[2].pixels_16.size() == 6);
    CHECK(doc.images[2].pixels_16[0] == 0x514bu);
    // 3: JPEG loaded into 16-bit pixels; the file's (240, 120, 40) is RGB555
    // (30, 15, 5), which the compression may move by one step.
    CHECK(doc.images[3].loaded && doc.images[3].pixels_16.size() == 8);
    for (const uint16_t sample : doc.images[3].pixels_16) {
        CHECK(std::abs((sample >> 10) - 30) <= 1);
        CHECK(std::abs(((sample >> 5) & 0x1f) - 15) <= 1);
        CHECK(std::abs((sample & 0x1f) - 5) <= 1);
    }
    // 4: 300px PNG allowed because max_side is 4096
    CHECK(
        doc.images[4].loaded && doc.images[4].width == 300 && doc.images[4].pixels_16.size() == 600
    );
    // Grey 128 packs to RGB555 (16, 16, 16).
    CHECK(doc.images[4].pixels_16[0] == 0x4210u);
    // 5: GAF invoked env.missing
    CHECK((missing_state.exts == std::vector<std::string>{"gaf"}));

    // Painting selects the markup font into the device again for its text.
    CHECK(document_height(doc) > 0);
    font_state.selects = 0;
    CHECK(document_paint(doc));
    CHECK(font_state.binds > 0 && font_state.selects > 0);
    CHECK(doc.canvas.bound_font == 42u);
    const PixelSurface* s16 = document_surface_16(doc);
    CHECK(s16 != nullptr && s16->pixels != nullptr && s16->width == 320);
    CHECK(s16->height == doc.canvas.surface.height && s16->height > 0);
    const int32_t pitch16 = html_even_pixel_pitch(*s16);
    // Verify GAME_RENDER bottom-up 16-bit copy on the 16-bit canvas:
    // row 1 (0x1003, 0x1004, 0x1005) sits at y = head.y; row 0 (0x1000..) at head.y - 1.
    const Image& gi = doc.images[0];
    CHECK(s16->pixels[gi.head.y * pitch16 + gi.head.x] == 0x1003u);
    CHECK(s16->pixels[(gi.head.y - 1) * pitch16 + gi.head.x] == 0x1000u);
    // Verify GIF 16-bit samples went straight to the 16-bit canvas bottom-up.
    const Image& gif_img = doc.images[1];
    CHECK(s16->pixels[gif_img.head.y * pitch16 + gif_img.head.x] == 0x3333u);
    CHECK(s16->pixels[(gif_img.head.y - 1) * pitch16 + gif_img.head.x] == 0x1111u);

    // Without a supplier, GAME_RENDER paints the 16-bit midpoint-displacement placeholder.
    Environment no_supplier = env;
    no_supplier.game_images = {};
    Document placeholder_doc;
    document_init(placeholder_doc, no_supplier);
    document_set_width(placeholder_doc, 40);
    CHECK(document_load(
        placeholder_doc, "<BODY><GAME_RENDER TYPE=\"minimap\" PARAM=\"1\" WIDTH=4 HEIGHT=4></BODY>"
    ));
    CHECK(placeholder_doc.images.size() == 1 && !placeholder_doc.images[0].loaded);
    CHECK(document_paint(placeholder_doc));
    const PixelSurface* ps16 = document_surface_16(placeholder_doc);
    CHECK(ps16 != nullptr && placeholder_doc.shimmer.frame == 1u);
    const int32_t ppitch = html_even_pixel_pitch(*ps16);
    const Image& pimg = placeholder_doc.images[0];
    CHECK(ps16->pixels[(pimg.head.y - pimg.height) * ppitch + pimg.head.x] != k_canvas_clear_16);
    CHECK(
        ps16->pixels[(pimg.head.y - 1) * ppitch + pimg.head.x + pimg.width - 1] != k_canvas_clear_16
    );

    // Reloading a game picture without a supplier keeps it unloaded.
    document_reload_image(placeholder_doc, "", "");
    CHECK(!placeholder_doc.images[0].loaded);

    // Reloading a document destroys previous game images cleanly.
    CHECK(document_load(doc, "<BODY>reloaded</BODY>"));
    CHECK(doc.images.empty());
}

// Picture-size limits are strict comparisons: a side equal to max_side
// loads, a wider side does not load even when the other side is small.
// Unknown extensions and TSF files report through env.missing, and a bad
// PNG reached by extension reports failure to its caller.
void test_kingdoms_picture_boundaries() {
    FixedBackend backend;
    MemoryFiles files;
    files.files["tile.pcx"] = sample_pcx(3, 2, 160);
    files.files["wide.pcx"] = sample_pcx(5, 2, 160);
    files.files["photo.jpg"] = sample_jpeg(4, 2);
    files.files["small.png"] =
        encode_png({4, 1, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(4, 128));
    files.files["big.png"] =
        encode_png({300, 2, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(600, 128));
    files.files["bad.png"] = {'n', 'o'};
    files.files["data.xyz"] = {1, 2, 3};
    files.files["a.tsf"] = {4, 5, 6};
    files.files["icon.gif"] = {'G', 'I', 'F', '8', '9', 'a'};

    struct GifState {
        int32_t width = 5;
        int32_t height = 2;
        int32_t calls = 0;
    } gif_state{};

    struct MissingState {
        std::vector<std::string> exts;
    } missing_state{};

    Environment env{};
    env.text = fixed_backend(&backend);
    env.files = FileReader{&files, read_memory};
    env.palette = grey_palette();
    env.pictures.by_extension = true;
    env.pictures.game_render = true;
    env.pictures.max_side = 4;
    env.gif.user = &gif_state;
    env.gif.read = [](void* user, const std::vector<uint8_t>&, GifPicture* out) {
        auto* s = static_cast<GifState*>(user);
        ++s->calls;
        out->width = s->width;
        out->height = s->height;
        out->row_pixels = 0;
        out->pixels.assign(
            static_cast<std::size_t>(s->width) * static_cast<std::size_t>(s->height), 0x1111u
        );
        out->loaded = true;
        return true;
    };
    env.missing.user = &missing_state;
    env.missing.fail = [](void* user, const char* ext) {
        static_cast<MissingState*>(user)->exts.emplace_back(ext);
    };

    Document doc;
    document_init(doc, env);
    document_set_width(doc, 320);
    CHECK(document_load(
        doc,
        "<BODY>"
        "<IMG SRC=\"tile.pcx\" WIDTH=9 HEIGHT=7> "
        "<IMG SRC=\"wide.pcx\"> "
        "<IMG SRC=\"photo.jpg\"> "
        "<IMG SRC=\"small.png\"> "
        "<IMG SRC=\"big.png\"> "
        "<IMG SRC=\"icon.gif\"> "
        "<IMG SRC=\"data.xyz\"> "
        "<IMG SRC=\"a.tsf\">"
        "</BODY>"
    ));
    CHECK(doc.images.size() == 8);
    CHECK(doc.images[0].loaded && doc.images[0].width == 4 && doc.images[0].height == 4);
    CHECK(!doc.images[1].loaded && doc.images[1].pixels_16.empty());
    CHECK(doc.images[2].loaded);
    CHECK(doc.images[3].loaded);
    CHECK(!doc.images[4].loaded && doc.images[4].pixels_16.empty());
    CHECK(!doc.images[5].loaded);
    CHECK((missing_state.exts == std::vector<std::string>{"xyz", "tsf"}));

    // Reloading keeps the displayed size overrides.
    document_reload_image(doc, "tile.pcx", "tile.pcx");
    CHECK(doc.images[0].loaded && doc.images[0].width == 4 && doc.images[0].height == 4);

    // A PNG without a signature fails through the extension dispatch.
    CHECK(!image_load_picture(doc, 3, "bad.png", 0, 0, nullptr));
    // A TSF file reports success once its missing reader has been told.
    CHECK(image_load_picture(doc, 7, "a.tsf", 0, 0, nullptr));
    files.files["sprite.gaf"] = {1, 2, 3, 4};
    CHECK(image_load_picture(doc, 6, "sprite.gaf", 0, 0, nullptr));

    // A PCX exactly as wide as the limit loads; a wider JPEG does not.
    files.files["exact.pcx"] = sample_pcx(4, 2, 160);
    files.files["big.jpg"] = sample_jpeg(8, 2);
    Document limits;
    document_init(limits, env);
    document_set_width(limits, 320);
    CHECK(
        document_load(limits, "<BODY><IMG SRC=\"exact.pcx\" HEIGHT=1> <IMG SRC=\"big.jpg\"></BODY>")
    );
    CHECK(limits.images.size() == 2);
    CHECK(limits.images[0].loaded && limits.images[0].height == 1);
    CHECK(!limits.images[1].loaded);

    // A picture too large to show is told by its file's heading, before a pixel
    // of it is decoded: these files end soon after their headings.
    const auto heading_of = [](std::vector<uint8_t> bytes, std::size_t keep) {
        bytes.resize(std::min(bytes.size(), keep));
        return bytes;
    };
    constexpr std::size_t k_pcx_heading = 128;
    const auto start_of_scan = [](const std::vector<uint8_t>& bytes) {
        constexpr std::array<uint8_t, 2> marker{0xFF, 0xDA};
        const auto at =
            std::search(bytes.begin(), bytes.end(), marker.begin(), marker.end()) - bytes.begin();
        return static_cast<std::size_t>(at) + 14; // the marker and its fields
    };
    files.files["cut.pcx"] = heading_of(sample_pcx(6, 2, 160), k_pcx_heading);
    const std::vector<uint8_t> jpeg = sample_jpeg(8, 2);
    files.files["cut.jpg"] = heading_of(jpeg, start_of_scan(jpeg));
    files.files["cut.gif"] = {'G', 'I', 'F', '8', '9', 'a', 7, 0, 2, 0};
    files.files["fits.gif"] = {'G', 'I', 'F', '8', '9', 'a', 4, 0, 2, 0};
    gif_state.width = 4;
    gif_state.calls = 0;
    Document headings;
    document_init(headings, env);
    document_set_width(headings, 320);
    CHECK(document_load(
        headings, "<BODY><IMG SRC=\"cut.pcx\"> <IMG SRC=\"cut.jpg\"> <IMG SRC=\"cut.gif\"></BODY>"
    ));
    CHECK(headings.images.size() == 3);
    CHECK(headings.images[0].source_width == 6 && headings.images[0].source_height == 2);
    CHECK(headings.images[1].source_width == 8 && headings.images[1].source_height == 2);
    CHECK(headings.images[2].source_width == 7 && headings.images[2].source_height == 2);
    for (const Image& image : headings.images)
        CHECK(!image.loaded && image.pixels_16.empty() && image.samples == 0);
    CHECK(gif_state.calls == 0);
    CHECK(document_load(headings, "<BODY><IMG SRC=\"fits.gif\"></BODY>"));
    CHECK(gif_state.calls == 1 && headings.images[0].loaded);

    // An explicit size of 1 on a GIF keeps 1, not the reader's size.
    gif_state.width = 2;
    gif_state.height = 3;
    Document gif_doc;
    document_init(gif_doc, env);
    document_set_width(gif_doc, 40);
    CHECK(document_load(gif_doc, "<BODY><IMG SRC=\"icon.gif\" WIDTH=1 HEIGHT=1></BODY>"));
    CHECK(gif_doc.images.size() == 1 && gif_doc.images[0].loaded);
    CHECK(gif_doc.images[0].width == 1 && gif_doc.images[0].height == 1);
    // A GIF as tall as the limit loads.
    gif_state.width = 2;
    gif_state.height = 4;
    Document gif_tall;
    document_init(gif_tall, env);
    document_set_width(gif_tall, 40);
    CHECK(document_load(gif_tall, "<BODY><IMG SRC=\"icon.gif\"></BODY>"));
    CHECK(gif_tall.images.size() == 1 && gif_tall.images[0].loaded);
    CHECK(gif_tall.images[0].row_pixels == 2);

    // A 1x1 PNG and a PNG as tall as the limit both fill their 16-bit rows.
    files.files["one.png"] =
        encode_png({1, 1, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(1, 128));
    files.files["tall.png"] =
        encode_png({1, 4, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(4, 128));
    Document tiny;
    document_init(tiny, env);
    document_set_width(tiny, 40);
    CHECK(document_load(tiny, "<BODY><IMG SRC=\"one.png\"> <IMG SRC=\"tall.png\"></BODY>"));
    CHECK(tiny.images.size() == 2);
    files.files["rgb.png"] = encode_png(
        {2, 1, 8, oa::formats::png::ColorType::rgb}, std::vector<uint8_t>{255, 0, 0, 0, 0, 255}
    );
    files.files["one.jpg"] = sample_jpeg(4, 1);
    CHECK(document_load(
        tiny,
        "<BODY><IMG SRC=\"one.png\"> <IMG SRC=\"tall.png\" HEIGHT=1> <IMG SRC=\"rgb.png\"> "
        "<IMG SRC=\"one.jpg\"></BODY>"
    ));
    CHECK(tiny.images.size() == 4);
    CHECK(tiny.images[1].height == 1);
    CHECK(tiny.images[2].loaded && tiny.images[2].pixels_16.size() == 2);
    CHECK(tiny.images[2].pixels_16[0] == 0x7c00u && tiny.images[2].pixels_16[1] == 0x001fu);
    CHECK(tiny.images[3].loaded && tiny.images[3].pixels_16.size() == 4);
    CHECK(tiny.images[0].loaded && tiny.images[0].pixels_16.size() == 1);
    CHECK(tiny.images[0].pixels_16[0] == 0x4210u);
    CHECK(tiny.images[1].loaded && tiny.images[1].pixels_16.size() == 4);

    // A palette index beyond the palette reads as that grey value, and an
    // in-range index reads its palette colour: index 200 packs to
    // RGB555 (25, 25, 25), index 8, the first one past the palette, to
    // (1, 1, 1) and palette blue 255 to (0, 0, 31).
    const oa::formats::png::Rgb pal[8] = {{255, 0, 0}, {0, 0, 255}};
    std::vector<uint8_t> pal_file;
    CHECK(
        oa::formats::png::write(
            oa::formats::png::Image{
                {3, 1, 8, oa::formats::png::ColorType::palette},
                pal,
                std::vector<uint8_t>{200, 1, 8}
            },
            &pal_file
        )
    );
    files.files["pal.png"] = pal_file;
    Document pal_doc;
    document_init(pal_doc, env);
    document_set_width(pal_doc, 40);
    CHECK(document_load(pal_doc, "<BODY><IMG SRC=\"pal.png\"></BODY>"));
    CHECK(pal_doc.images.size() == 1 && pal_doc.images[0].loaded);
    CHECK(pal_doc.images[0].pixels_16.size() == 3);
    CHECK(pal_doc.images[0].pixels_16[0] == 0x6739u);
    CHECK(pal_doc.images[0].pixels_16[1] == 0x001fu);
    CHECK(pal_doc.images[0].pixels_16[2] == 0x0421u);

    // Drawing a picture whose bottom row sits above the 16-bit surface
    // writes nothing into it.
    Document above;
    document_init(above, env);
    document_set_width(above, 40);
    CHECK(document_load(above, "<BODY><IMG SRC=\"icon.gif\"></BODY>"));
    gif_state.width = 2;
    gif_state.height = 2;
    CHECK(document_load(above, "<BODY><IMG SRC=\"icon.gif\"></BODY>"));
    CHECK(document_paint(above));
    above.images[0].head.y = -1;
    above.canvas.pixels_16.assign(8, k_canvas_clear_16);
    above.canvas.surface_16.pixels = above.canvas.pixels_16.data();
    above.canvas.surface_16.width = 4;
    above.canvas.surface_16.height = 2;

    struct FlushLog {
        int32_t calls{};
    } flush_log{};

    above.canvas.surface_16.flush_user = &flush_log;
    above.canvas.surface_16.flush = [](void* user) { ++static_cast<FlushLog*>(user)->calls; };
    detail::image_draw(above, 0);
    CHECK(flush_log.calls == 1);
    CHECK(std::all_of(above.canvas.pixels_16.begin(), above.canvas.pixels_16.end(), [](uint16_t v) {
        return v == k_canvas_clear_16;
    }));
    // A picture with no rows above the surface still runs its placeholder
    // fill, which advances the shimmer frame without writing a pixel.
    above.images[0].pixels_16.clear();
    above.shimmer.frame = 0;
    detail::image_draw(above, 0);
    CHECK(above.shimmer.frame == 1);
    // A surface with no recorded height still receives the copy.
    above.images[0].pixels_16 = {0x1111u, 0x1111u, 0x1111u, 0x1111u};
    above.images[0].head.y = 1;
    above.canvas.surface_16.height = 0;
    detail::image_draw(above, 0);
    CHECK(above.canvas.pixels_16[4] == 0x1111u);

    // A document with no text leaves the canvas with no current font.
    Document image_only;
    document_init(image_only, env);
    document_set_width(image_only, 40);
    CHECK(document_load(image_only, "<BODY><IMG SRC=\"tile.pcx\"></BODY>"));
    CHECK(document_height(image_only) > 0);
    CHECK(image_only.canvas.font == -1);
}

// A table with three unlike columns places the second row's cells under
// their own columns, and a cell's 16-bit background stops at its right edge.
void test_kingdoms_table_and_cell_fill() {
    Fixture f(200);
    CHECK(document_load(
        f.doc,
        "<TABLE><TR><TD WIDTH=10>a</TD><TD WIDTH=20>b</TD><TD WIDTH=30>c</TD></TR>"
        "<TR><TD>d</TD><TD>e</TD><TD><H1>f</H1></TD></TR></TABLE>"
    ));
    CHECK(f.doc.cells.size() == 6);
    CHECK(document_height(f.doc) > 0);
    CHECK(f.doc.cells[3].head.x == 0);
    CHECK(f.doc.cells[5].head.x == 32);
    CHECK(f.doc.cells[5].head.y > f.doc.cells[2].head.y);
    CHECK(f.doc.tables[0].row_heights[1] > f.doc.tables[0].row_heights[0]);
    // Laying out again after painting forgets the current font.
    CHECK(document_paint(f.doc));
    f.doc.canvas.font = 0;
    const int32_t rect[4] = {0, 0, 200, 100};
    CHECK(flow_layout(f.doc, 0, rect));
    CHECK(f.doc.canvas.font == -1);

    FixedBackend backend;
    MemoryFiles files;
    Environment env{};
    env.text = fixed_backend(&backend);
    env.files = FileReader{&files, read_memory};
    env.palette = grey_palette();
    env.pictures.by_extension = true;
    env.pictures.game_render = true;
    env.pictures.max_side = 4096;
    Document doc;
    document_init(doc, env);
    document_set_width(doc, 120);
    CHECK(document_load(
        doc, "<TABLE><TR><TD BGCOLOR=\"404040\" WIDTH=20>x</TD><TD>y</TD></TR></TABLE>"
    ));
    CHECK(document_paint(doc));
    const PixelSurface* s16 = document_surface_16(doc);
    CHECK(s16 != nullptr && s16->pixels != nullptr);
    const int32_t pitch16 = html_even_pixel_pitch(*s16);
    const Cell& cell = doc.cells[0];
    const int32_t y = cell.head.y - 1;
    // Grey 64 packs to RGB555 (8, 8, 8) inside the cell and stops there.
    CHECK(s16->pixels[y * pitch16 + cell.head.x] == 0x2108u);
    CHECK(s16->pixels[y * pitch16 + cell.head.x + 20] == k_canvas_clear_16);
    // With the game picture rules switched off, the 16-bit cell fill stops
    // even though the surface is still there.
    doc.env.pictures.game_render = false;
    std::fill(doc.canvas.pixels_16.begin(), doc.canvas.pixels_16.end(), k_canvas_clear_16);
    CHECK(document_paint(doc));
    CHECK(s16->pixels[y * pitch16 + cell.head.x] == k_canvas_clear_16);
}

// Sizes no page has are cut, and what is left of the page is drawn.
void test_page_bounds() {
    FixedBackend backend;
    MemoryFiles files;
    Environment env{};
    env.text = fixed_backend(&backend);
    env.files = FileReader{&files, read_memory};
    env.palette = grey_palette();
    env.pictures = {.max_side = 4096, .by_extension = true, .game_render = true};
    env.game_images.fill =
        [](void*, const char*, uint16_t* bitmap, int32_t width, int32_t height, const char*) {
            std::fill_n(bitmap, width * height, uint16_t{0x1234});
        };
    Document doc;
    document_init(doc, env);
    document_set_width(doc, 320);
    const auto open = [&](const std::string& markup) {
        CHECK(document_load(doc, markup));
        CHECK(document_paint(doc));
        const int32_t height = document_height(doc);
        CHECK(height > 0 && height <= k_max_page_rows);
        CHECK(document_surface_16(doc)->height >= height);
        return height;
    };
    const auto last_word = [&] { return text_of(doc, static_cast<int32_t>(doc.texts.size()) - 1); };

    // A game picture is cut to 256 a side, also when it is drawn again.
    for (const char* size : {"40000", "2147483647", "2147483648000"}) {
        const std::string side = size;
        open(
            "<BODY><GAME_RENDER TYPE=rank PARAM=1 WIDTH=" + side + " HEIGHT=" + side +
            "> tail</BODY>"
        );
        CHECK(doc.images.size() == 1 && last_word() == "tail");
        if (doc.images.size() != 1)
            continue;
        CHECK(doc.images[0].width <= 256 && doc.images[0].height <= 256);
        CHECK(doc.images[0].game.bitmap.size() <= 256u * 256u);
        document_reload_image(doc, "", "");
        CHECK(doc.images[0].game.bitmap.size() <= 256u * 256u);
    }
    open("<BODY><GAME_RENDER TYPE=rank PARAM=1 WIDTH=40000 HEIGHT=40000></BODY>");
    CHECK(doc.images.size() == 1 && doc.images[0].loaded && doc.images[0].width == 256);
    open("<BODY><GAME_RENDER TYPE=rank PARAM=1 WIDTH=-5 HEIGHT=-70000> tail</BODY>");
    CHECK(doc.images.size() == 1 && doc.images[0].width == 0 && doc.images[0].height == 0);
    CHECK(!doc.images[0].loaded && last_word() == "tail");

    // The pictures of a page share one bound, and those past it are left out.
    std::string many = "<BODY>";
    for (int32_t i = 0; i < 300; ++i)
        many += "<GAME_RENDER TYPE=rank PARAM=1 WIDTH=256 HEIGHT=256><BR>";
    open(many + "tail</BODY>");
    CHECK(doc.images.size() == 256 && last_word() == "tail");
    CHECK(doc.picture_samples == k_max_picture_samples);
    open("<BODY><GAME_RENDER TYPE=rank PARAM=1 WIDTH=2 HEIGHT=3></BODY>");
    CHECK(doc.images.size() == 1 && doc.picture_samples == 6);

    // Decoded pictures count too, once however often they are read again.
    files.files["small.png"] =
        encode_png({4, 1, 8, oa::formats::png::ColorType::grey}, std::vector<uint8_t>(4, 128));
    open("<BODY><IMG SRC=\"small.png\" WIDTH=9000 HEIGHT=-3></BODY>");
    CHECK(doc.images[0].loaded && doc.images[0].width == 256 && doc.picture_samples == 4);
    document_reload_image(doc, "small.png", "small.png");
    CHECK(doc.images[0].loaded && doc.picture_samples == 4);

    // Margins, spacing, rows, columns and letters.
    open("<BODY TOPMARGIN=2000000000 LEFTMARGIN=2000000000>word</BODY>");
    CHECK(doc.flows[0].pad_y == 4096 && doc.flows[0].pad_x == 4096);
    std::string rows = "<BODY><TABLE ROWSPACING=2000000000 COLSPACING=-2000000000>";
    for (int32_t i = 0; i < 40; ++i)
        rows += "<TR HEIGHT=2000000000><TD WIDTH=2000000000 BGCOLOR=404040>x</TD>"
                "<TD WIDTH=-2000000000>y</TD></TR>";
    CHECK(open(rows + "</TABLE></BODY>") == k_max_page_rows);
    CHECK(doc.tables[0].row_spacing == 4096 && doc.tables[0].column_spacing == -4096);
    CHECK((doc.tables[0].column_widths == std::vector<int32_t>{4096, -4096}));
    open(
        "<BODY><FONT SIZE=2000000000>a</FONT><FONT SIZE=+2000000000>b</FONT>"
        "<FONT SIZE=-2000000000>c</FONT></BODY>"
    );
    for (const auto& [word, height] : {std::pair{0, -256}, std::pair{1, -256}, std::pair{2, 256}})
        CHECK(doc.fonts[static_cast<std::size_t>(doc.texts[word].font)].height == height);

    // A wide row above many rows makes a grid of nine million cells.
    std::string grid = "<BODY><TABLE><TR>";
    for (int32_t i = 0; i < 3000; ++i)
        grid += "<TD>x</TD>";
    grid += "</TR>";
    for (int32_t i = 0; i < 3000; ++i)
        grid += "<TR></TR>";
    open(grid + "</TABLE>tail</BODY>");
    CHECK(doc.tables[0].cells.size() == k_max_table_cells && last_word() == "tail");

    // Tags inside each other without end.
    std::string nested = "<BODY>";
    for (int32_t i = 0; i < 200000; ++i)
        nested += "<B>";
    open(nested + "tail</BODY>");
    CHECK(doc.texts.size() == 1 && last_word() == "tail");
    nested = "<BODY>";
    for (int32_t i = 0; i < 50000; ++i)
        nested += "<TABLE><TR><TD>";
    open(nested + "tail</BODY>");
    CHECK(doc.texts.size() == 1 && last_word() == "tail");
}

// A typed text keeps the tags that change its look and loses the others.
void test_field_markup() {
    constexpr std::pair<const char*, const char*> texts[] = {
        {"plain & simple", "plain & simple"},
        {"<b>a</b><I>b</I><u>c</u><BR><P>", "<b>a</b><I>b</I><u>c</u><BR><P>"},
        {"<CENTER><H1>a</H1><H2>b</H2><H3>c</H3></CENTER>",
         "<CENTER><H1>a</H1><H2>b</H2><H3>c</H3></CENTER>"},
        {"<font size=+2 color=\"ff0000\" face='Times New Roman' x=1>a</font>",
         "<FONT COLOR=\"ff0000\" FACE=\"Times New Roman\" SIZE=\"+2\">a</font>"},
        // A quote left open ends with its tag.
        {"<FONT FACE=\"a>b", "<FONT FACE=\"a\">b"},
        {"<FONT FACE='a\"b'>c", "<FONT>c"},
        {"a<GAME_RENDER TYPE=minimap PARAM=1 WIDTH=9 HEIGHT=9>b", "ab"},
        {"<A HREF=\"#Remote#/x.htm\">a</A>", "a"},
        {"< \t a href=x>a</a >", "a"},
        {"<IMG SRC=\"../../secret.png\">a", "a"},
        {"<TABLE><TR HEIGHT=9><TD>a</TD></TR></TABLE>", "a"},
        {"</BODY></HTML><BODY TOPMARGIN=9>a", "a"},
        {"<A <IMG SRC=x>a", "a"},
        {"a <grin> b <!-- c -->", "a <grin> b <!-- c -->"},
        {"1 < 2", "1 &lt; 2"},
        {"<A HREF=x", "&lt;A HREF=x"},
        {"<<B>a", "<<B>a"},
        {"", ""},
    };
    for (const auto& [text, markup] : texts) {
        CHECK(field_markup(text) == markup);
        if (field_markup(text) != markup)
            std::fprintf(stderr, "%s became %s\n", text, field_markup(text).c_str());
    }
}

// Loads a picture whose reader does not exist with no missing hook
// installed: the program ends here, so this only returns when run as the
// probe child and the end-the-program path is broken.
int missing_probe() {
    FixedBackend backend;
    MemoryFiles files;
    files.files["sprite.gaf"] = {1, 2, 3, 4};
    Environment env{};
    env.text = fixed_backend(&backend);
    env.files = FileReader{&files, read_memory};
    env.palette = grey_palette();
    env.pictures.by_extension = true;
    env.pictures.game_render = true;
    Document doc;
    document_init(doc, env);
    document_set_width(doc, 40);
    (void)document_load(doc, "<BODY><IMG SRC=\"sprite.gaf\"></BODY>");
    return 0;
}

// With no missing hook, a picture whose reader does not exist ends the
// program: the probe child must not exit cleanly.
void test_missing_reader_ends_program(const char* argv0) {
    const std::string command = std::string("\"") + argv0 + "\" missing-probe";
    CHECK(std::system(command.c_str()) != 0);
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "missing-probe") == 0)
        return missing_probe();
    test_key_matching();
    test_entities();
    test_decode_int();
    test_attributes();
    test_runs_and_body();
    test_whitespace();
    test_breaks();
    test_fonts();
    test_close_tags();
    test_line_layout();
    test_unspaced_rows();
    test_center_and_align();
    test_table_layout();
    test_links();
    test_paint();
    test_png_loading();
    test_images();
    test_placeholder_pattern();
    test_shimmer_primitives();
    test_markup_palette();
    test_reload_keeps_width();
    test_base_node_defaults();
    test_body_color_and_valign();
    test_flow_fields();
    test_ta_defaults_unchanged();
    test_kingdoms_16bit_drawer();
    test_kingdoms_picture_boundaries();
    test_kingdoms_table_and_cell_fill();
    test_page_bounds();
    test_field_markup();
    test_missing_reader_ends_program(argv[0]);
    if (g_failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", g_failures);
        return 1;
    }
    std::puts("markup tests passed");
    return 0;
}
