// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"

#include "oa/base/text.hpp"
#include "oa/boneyards/html_host_fonts.hpp"
#include "oa/boneyards/screens/widgets.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/kingdoms/present/core/render_core_06.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"
#include "oa/platform/fonts.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string_view>
#include <utility>

namespace oa::boneyards::kingdoms_ui_screens_by_profile {
namespace {

namespace html = oa::boneyards::html;
using oa::base::text::iequals;

/// What the page reads while its file is missing.
constexpr const char* kWaitingPage = "<BODY>\nWaiting for contents list to load.\n<BODY>\n";
constexpr const char* kPageFace = "TIMES NEW ROMAN";
/// The longest side of a picture on a page.
constexpr int32_t kLongestSide = 4096;
/// Rows the page moves for a step of its slider.
constexpr int32_t kRowsPerStep = 3;
constexpr int32_t kLeftColumns = 256;
constexpr int32_t kRightColumns = 64;

/// A list of rank pictures and the sequence a page draws from it.
struct RankPictures {
    std::string_view file{};
    std::string_view sequence{};
};

constexpr RankPictures kRanks{"png ranks/BYPlayerRankIcons.tsf", "BYPlayerRankIcons"};
constexpr RankPictures kCrusadesRanks{"bymetaplayer/BYMetaPlayer.tsf", "BYPlayerMetaRankIcons"};
constexpr std::string_view kPictureFolder = "anims/";
constexpr const char* kRankKind = "rank";
constexpr const char* kCrusadesKind = "metarank";
/// The Crusades side whose ranks follow the other side's in the list.
constexpr int32_t kSecondSide = 2;
constexpr int32_t kRanksPerSide = 10;

/// Passes an object the markup only reads through its untyped context.
template <typename Object>
void* context_of(const Object& object) {
    return const_cast<Object*>(&object);
}

/// Reads a game file for the markup's picture decoder. The War Room's pages
/// and their pictures are installed as loose files, beside the keyed archives.
bool read_file(void* user, const char* path, std::vector<uint8_t>* out) {
    const auto found = static_cast<const oa::AssetStore*>(user)->read_if_present(
        path, oa::LoosePolicy::prefer_loose
    );
    if (!found)
        return false;
    const auto* bytes = reinterpret_cast<const uint8_t*>(found->bytes.data());
    out->assign(bytes, bytes + found->bytes.size());
    return true;
}

/// Reads a GIF's first picture. Its samples are in the page's own colours.
bool read_gif(void* /*user*/, const std::vector<uint8_t>& bytes, html::GifPicture* out) {
    namespace core = oa::kingdoms::present::core;
    core::ImageBuffers buffers;
    core::Giffile file{};
    core::imagefile::construct(file, 0);
    std::istringstream input(std::string(bytes.begin(), bytes.end()));
    if (!core::render_read_gif(file, buffers, input) || file.count() == 0)
        return false;
    const core::GifFrame frame = file.frame(buffers, 0);
    out->width = static_cast<int32_t>(frame.width);
    out->height = static_cast<int32_t>(frame.height);
    out->pixels.resize(std::size_t{frame.width} * frame.height);
    std::memcpy(
        out->pixels.data(),
        buffers.bytes(frame.samples).data(),
        out->pixels.size() * sizeof out->pixels.front()
    );
    out->loaded = true;
    return true;
}

/// Reads the pictures a list names, in order, each a file in the list's folder.
std::vector<std::string>
listed_pictures(const oa::AssetStore& files, std::string_view list, std::string_view sequence) {
    std::string path = std::string(kPictureFolder) + std::string(list);
    std::ranges::replace(path, '\\', '/');
    std::vector<uint8_t> bytes;
    if (!read_file(context_of(files), path.c_str(), &bytes))
        return {};
    const auto parsed =
        oa::formats::tsf::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    const auto found = std::ranges::find_if(parsed.sequences, [&](const auto& s) {
        return iequals(s.name, sequence);
    });
    if (found == parsed.sequences.end())
        return {};
    std::vector<std::string> pictures;
    for (const auto& frame : found->frames)
        pictures.push_back(
            frame.layers.empty()
                ? std::string{}
                : path.substr(0, path.rfind('/') + 1) + frame.layers.front().filename
        );
    return pictures;
}

/// Draws an installed picture, or leaves the samples as they are without one.
void draw_file(
    const oa::AssetStore& files,
    const std::string& path,
    uint16_t* samples,
    int32_t width,
    int32_t height
) {
    html::Document reader;
    html::Environment env{};
    env.files = {context_of(files), read_file};
    env.pictures.game_render = true;
    html::document_init(reader, env);
    reader.images.emplace_back();
    if (path.empty() || !html::image_load_png(reader, 0, path.c_str(), 0, 0, nullptr))
        return;
    const html::Image& picture = reader.images.front();
    if (!picture.loaded)
        return;
    const int32_t columns = std::min(width, picture.source_width);
    const int32_t rows = std::min(height, picture.source_height);
    // One byte a pixel is a palette picture, whose clear entry shows the page.
    const bool indexed = picture.row_bytes == picture.source_width;
    for (int32_t y = 0; y < rows; ++y) {
        for (int32_t x = 0; x < columns; ++x) {
            const auto at =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.row_bytes) +
                static_cast<std::size_t>(x);
            if (indexed && picture.pixels[at] == html::k_png_surface_key_index)
                continue;
            samples
                [static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                 static_cast<std::size_t>(x)] =
                    picture.pixels_16
                        [static_cast<std::size_t>(y) *
                             static_cast<std::size_t>(picture.row_pixels) +
                         static_cast<std::size_t>(x)];
        }
    }
}

/// Leaves every sample clear.
void clear(uint16_t* samples, int32_t width, int32_t height) {
    std::fill_n(
        samples,
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
        html::k_canvas_clear_16
    );
}

/// Reads a page's field, a looked-up tag's text.
bool field_text(void* context, const char* tag, const char** value) {
    const auto& fields = *static_cast<const PageFields*>(context);
    const auto found = fields.find(std::string_view(tag));
    if (found == fields.end())
        return false;
    *value = found->second.c_str();
    return true;
}

/// Bytes of the longest text a field holds, its end included.
constexpr std::size_t kFieldCapacity = 0x400;

/// The fields of a profile the pages name.
constexpr const char* kPageFields[] = {
    "LOGINNAME",
    "VISITCOUNT",
    "BONETIME",
    "PAGEIGNORE",
    "DISCONNECTS",
    "CONTACTINFO",
    "BIOBOX",
    "CRUSADES_JOINDATE",
    "CRUSADES_ALLEGIANCE",
    "CRUSADES_RANK",
    "CRUSADES_RANK_TITLE",
};

} // namespace

bool read_profile_field(void* context, const char* key, std::string& text) {
    const auto& fields = *static_cast<const screens::ProfileFields*>(context);
    char value[kFieldCapacity] = {};
    if (fields.get_string(fields.user, key, value, sizeof value)) {
        text = value;
        return true;
    }
    int32_t number{};
    uint32_t count{};
    if (!fields.get_int(fields.user, key, &number)) {
        if (!fields.get_uint(fields.user, key, &count))
            return false;
        // The page prints an unsigned number as a signed one too.
        number = static_cast<int32_t>(count);
    }
    text = std::to_string(number);
    return true;
}

void add_profile_fields(const screens::ProfileFields& reply, PageFields& page) {
    for (const char* key : kPageFields)
        if (std::string text; read_profile_field(context_of(reply), key, text))
            page[key] = text;
}

void add_ladder_fields(
    int32_t ladder_id,
    int32_t ladder_subid,
    bool (*field)(void* context, const char* key, std::string& text),
    void* context,
    PageFields& page
) {
    constexpr int32_t war = 5;
    std::string text;
    if (ladder_id == war && (ladder_subid == 1 || ladder_subid == 2)) {
        constexpr const char* statistics[] = {
            "GC",
            "WS",
            "LS",
            "FWP",
            "WVP",
            "LVP",
            "STR",
            "STRC",
            "FL10",
            "WPA",
            "LPA",
            "WPV",
            "LPV",
            "WPZ",
            "LPZ",
            "WPT",
            "LPT",
            "LGR"
        };
        for (const char* key : statistics)
            if (field(context, key, text))
                page[std::string("5_1or2_") + key] = text;
        return;
    }
    if (ladder_id >= war)
        return;
    const std::string prefix = std::to_string(ladder_id) + "_" + std::to_string(ladder_subid) + "_";
    const bool scored = field(context, "USERSCORE", text);
    if (scored)
        page[prefix + "USERSCORE"] = text;
    for (const char* key : {"WS", "LS"}) {
        if (field(context, key, text))
            page[prefix + key] = text;
        else if (scored)
            page[prefix + key] = "0";
    }
    if (field(context, "FWP", text))
        page[prefix + "FWP"] = text;
}

int32_t rank_picture(const char* kind, const char* param, int32_t count) {
    int32_t place = 0;
    if (iequals(kind, kRankKind)) {
        place = std::atoi(param);
        if (place <= 0)
            return -1;
    } else if (iequals(kind, kCrusadesKind)) {
        int side = 0;
        int rank = 0;
        std::sscanf(param, "%d %d", &side, &rank);
        if (rank <= 0)
            return -1;
        place = rank - 1 + (side == kSecondSide ? kRanksPerSide : 0);
    } else
        return -1;
    return std::min(place, std::max(0, count - 1));
}

void draw_rank(
    const oa::AssetStore& files,
    const char* kind,
    const char* param,
    uint16_t* samples,
    int32_t width,
    int32_t height
) {
    const bool crusades = iequals(kind, kCrusadesKind);
    if (!crusades && !iequals(kind, kRankKind))
        return;
    clear(samples, width, height);
    const RankPictures& list = crusades ? kCrusadesRanks : kRanks;
    const auto pictures = listed_pictures(files, list.file, list.sequence);
    const int32_t index = rank_picture(kind, param, static_cast<int32_t>(pictures.size()));
    if (index >= 0 && !pictures.empty())
        draw_file(files, pictures[static_cast<std::size_t>(index)], samples, width, height);
}

void draw_listed_picture(
    const oa::AssetStore& files,
    std::string_view list,
    std::string_view sequence,
    int32_t index,
    uint16_t* samples,
    int32_t width,
    int32_t height
) {
    clear(samples, width, height);
    const auto pictures = listed_pictures(files, list, sequence);
    if (index >= 0 && static_cast<std::size_t>(index) < pictures.size())
        draw_file(files, pictures[static_cast<std::size_t>(index)], samples, width, height);
}

html::Environment
page_environment(const oa::AssetStore& files, html::ServiceFonts* fonts, bool draws_ranks) {
    html::Environment env{};
    if (fonts != nullptr)
        env.text = html::service_text_backend(fonts);
    env.files = {context_of(files), read_file};
    env.default_face = kPageFace;
    env.pictures = {.max_side = kLongestSide, .by_extension = true, .game_render = true};
    env.gif.read = read_gif;
    env.missing.fail = [](void*, const char* extension) {
        std::cerr << "error: a page names a picture of an unknown kind: " << extension << '\n';
    };
    if (draws_ranks)
        env.game_images = {
            context_of(files),
            [](void* user,
               const char* kind,
               uint16_t* samples,
               int32_t width,
               int32_t height,
               const char* param) {
                draw_rank(
                    *static_cast<const oa::AssetStore*>(user), kind, param, samples, width, height
                );
            }
        };
    return env;
}

ProfilePage::~ProfilePage() {
    html::service_fonts_clear(fonts_);
    oa::platform::font_library_close(library_);
}

void ProfilePage::open_fonts() {
    if (std::exchange(fonts_tried_, true))
        return;
    char error[0x200] = {};
    library_ = oa::platform::font_library_open(font_folder_.c_str(), error, sizeof error);
    if (library_ == nullptr) {
        std::cerr << "error: " << error << "; profiles show no words\n";
        return;
    }
    fonts_.service = html::host_font_service(library_);
}

void ProfilePage::load(const oa::AssetStore& files, const PageFields& fields) {
    open_fonts();
    std::string markup = kWaitingPage;
    if (std::vector<uint8_t> bytes; read_file(context_of(files), file_.c_str(), &bytes))
        markup.assign(bytes.begin(), bytes.end());
    void* lookup = context_of(fields);
    std::size_t size = 0;
    std::string page;
    if (screens::expand_template_tags(nullptr, &size, markup.c_str(), field_text, lookup)) {
        page.resize(size);
        screens::expand_template_tags(page.data(), &size, markup.c_str(), field_text, lookup);
        page.pop_back();
    }

    position_ = hidden_rows_ = 0;
    document_ = {};
    if (library_ != nullptr) {
        html::document_init(document_, page_environment(files, &fonts_, draws_ranks_));
        html::document_set_width(document_, view_.columns);
        if (html::document_load(document_, page) && html::document_paint(document_))
            hidden_rows_ = std::max(0, html::document_height(document_) - view_.rows);
    }
    copy_visible();
}

int32_t ProfilePage::last() const noexcept {
    return hidden_rows_ / kRowsPerStep;
}

void ProfilePage::scroll_to(int32_t position) {
    position = std::clamp(position, 0, last());
    if (position == position_)
        return;
    position_ = position;
    copy_visible();
}

void ProfilePage::copy_visible() {
    const auto samples = [](int32_t columns) {
        return static_cast<std::size_t>(columns) * html::k_keyed_page_rows;
    };
    left_.assign(samples(kLeftColumns), html::k_canvas_clear_16);
    right_.assign(samples(kRightColumns), html::k_canvas_clear_16);
    if (const auto* surface = html::document_surface_16(document_)) {
        // The slider counts up from the bottom, and a page just loaded is at
        // its very top even when its range is not a whole number of steps.
        const int32_t from_bottom =
            position_ == 0 ? hidden_rows_ : (last() - position_) * kRowsPerStep;
        html::html_copy_keyed_picture_pages(
            *surface,
            hidden_rows_,
            from_bottom,
            view_.rows,
            left_.data(),
            kLeftColumns,
            right_.data(),
            kRightColumns,
            0,
            0,
            {}
        );
    }
    pictures_ = {{
        {view_.left, kLeftColumns, html::k_keyed_page_rows, left_},
        {view_.right, kRightColumns, html::k_keyed_page_rows, right_},
    }};
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_profile
