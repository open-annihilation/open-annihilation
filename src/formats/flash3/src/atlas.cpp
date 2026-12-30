// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The install's Atlas is HTML, pictures, Flash movies and three Java class
// files. The converted copy keeps the HTML and the pictures. Each movie
// becomes its last frame, and the scrolling Java map becomes that picture in
// a box with the same places. Nothing is written into the install.

#include "oa/formats/flash3/atlas.hpp"

#include "oa/formats/flash3.hpp"
#include "oa/formats/png.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <span>
#include <sstream>
#include <string_view>
#include <system_error>
#include <vector>

namespace oa::formats::atlas {
namespace {

namespace fs = std::filesystem;

/// The path's UTF-8 spelling, with forward slashes.
///
/// On Windows the path is stored as UTF-16. Spelling it through the narrow
/// conversion throws when a name holds a character that conversion lacks.
std::string path_spelling(const fs::path& path) {
#if defined(_WIN32)
    const std::wstring& units = path.native();
    std::string out;
    out.reserve(units.size());
    for (size_t index = 0; index < units.size(); ++index) {
        char32_t character = static_cast<char32_t>(units[index]);
        if (character >= 0xD800 && character <= 0xDBFF && index + 1 < units.size()) {
            const char32_t next = static_cast<char32_t>(units[index + 1]);
            if (next >= 0xDC00 && next <= 0xDFFF) {
                character = 0x10000 + ((character - 0xD800) << 10) + (next - 0xDC00);
                ++index;
            } else {
                character = 0xFFFD;
            }
        } else if (character >= 0xDC00 && character <= 0xDFFF) {
            character = 0xFFFD;
        }
        if (character < 0x80) {
            out.push_back(static_cast<char>(character));
        } else if (character < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (character >> 6)));
            out.push_back(static_cast<char>(0x80 | (character & 0x3F)));
        } else if (character < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (character >> 12)));
            out.push_back(static_cast<char>(0x80 | ((character >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (character & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (character >> 18)));
            out.push_back(static_cast<char>(0x80 | ((character >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((character >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (character & 0x3F)));
        }
    }
    for (char& ch : out) {
        if (ch == '\\')
            ch = '/';
    }
    return out;
#else
    return path.native();
#endif
}

std::string lower_copy(std::string_view text) {
    std::string out(text);
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

bool ends_with(std::string_view text, std::string_view suffix) {
    return text.size() >= suffix.size() && text.substr(text.size() - suffix.size()) == suffix;
}

size_t find_ci(std::string_view text, std::string_view needle, size_t from = 0) {
    if (needle.empty() || from > text.size())
        return std::string_view::npos;
    const std::string hay = lower_copy(text.substr(from));
    const std::string pin = lower_copy(needle);
    const size_t at = hay.find(pin);
    return at == std::string::npos ? std::string_view::npos : from + at;
}

std::string read_file(const fs::path& path, std::string& problem) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        problem = "cannot read " + path_spelling(path);
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool write_file(const fs::path& path, std::string_view bytes, std::string& problem) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        problem = "cannot write " + path_spelling(path);
        return false;
    }
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        problem = "cannot write " + path_spelling(path);
        return false;
    }
    return true;
}

bool skipped_name(const fs::path& path) {
    const std::string name = lower_copy(path_spelling(path.filename()));
    const std::string ext = lower_copy(path_spelling(path.extension()));
    if (ext == ".swf" || ext == ".class")
        return true;
    return name == "autoflash.html" || name == "manflash.html";
}

/// Names a file in the stamp with what changes when it is written again.
std::string stamp_line(const std::string& name, uintmax_t size, fs::file_time_type written) {
    // The file clock's tick count; some libraries hold it in a 128-bit integer, which
    // std::to_string does not take.
    const auto when = static_cast<long long>(written.time_since_epoch().count());
    return name + "\t" + std::to_string(size) + "\t" + std::to_string(when);
}

/// Finds the file that replaces one of the install's; null when none does.
const Replacement* replacement_for(std::span<const Replacement> replacements, const fs::path& rel) {
    const std::string name = lower_copy(path_spelling(rel));
    const auto found = std::ranges::find_if(replacements, [&](const Replacement& replacement) {
        return lower_copy(replacement.name) == name;
    });
    return found == replacements.end() ? nullptr : &*found;
}

std::string fingerprint(const fs::path& root, std::span<const Replacement> replacements) {
    std::vector<std::string> lines;
    std::error_code error;
    for (fs::recursive_directory_iterator
             it(root, fs::directory_options::skip_permission_denied, error),
         end;
         it != end;
         it.increment(error)) {
        if (error)
            break;
        if (!it->is_regular_file(error))
            continue;
        const std::string rel = path_spelling(fs::relative(it->path(), root, error));
        if (error || rel.empty())
            continue;
        const uintmax_t size = it->file_size(error);
        lines.push_back(stamp_line(rel, size, it->last_write_time(error)));
    }
    for (const Replacement& replacement : replacements) {
        const uintmax_t size = fs::file_size(replacement.file, error);
        const auto written = fs::last_write_time(replacement.file, error);
        lines.push_back(stamp_line(path_spelling(replacement.file), size, written));
    }
    std::sort(lines.begin(), lines.end());
    std::string out;
    for (const std::string& line : lines)
        out += line + "\n";
    return out;
}

std::string strip_scripts(std::string html) {
    for (;;) {
        const size_t open = find_ci(html, "<script");
        if (open == std::string::npos)
            break;
        const size_t close = find_ci(html, "</script>", open);
        if (close == std::string::npos) {
            html.erase(open);
            break;
        }
        html.erase(open, close + 9 - open);
    }
    return html;
}

std::string swf_reference(std::string_view block) {
    const size_t at = find_ci(block, ".swf");
    if (at == std::string_view::npos)
        return {};
    size_t begin = at;
    while (begin > 0) {
        const char ch = block[begin - 1];
        if (ch == '"' || ch == '\'' || ch == '=' || ch == ' ' || ch == '\n' || ch == '\r' ||
            ch == '\t')
            break;
        --begin;
    }
    std::string ref(block.substr(begin, at + 4 - begin));
    for (char& ch : ref) {
        if (ch == '\\')
            ch = '/';
    }
    return ref;
}

std::string png_name(std::string swf) {
    if (ends_with(lower_copy(swf), ".swf"))
        swf.replace(swf.size() - 4, 4, ".png");
    return swf;
}

bool write_png(const fs::path& path, const flash3::Still& still, std::string& problem) {
    png::Header header;
    header.width = static_cast<uint32_t>(still.width);
    header.height = static_cast<uint32_t>(still.height);
    header.bit_depth = 8;
    header.color_type = png::ColorType::rgb;
    header.interlace = png::Interlace::none;
    png::Image image;
    image.header = header;
    image.rows = still.rgb;
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    std::vector<uint8_t> file;
    if (!png::write(image, &file)) {
        problem = "cannot encode " + path_spelling(path);
        return false;
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        problem = "cannot write " + path_spelling(path);
        return false;
    }
    out.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    return static_cast<bool>(out);
}

std::string still_markup(const flash3::Still& still, const std::string& src) {
    std::ostringstream html;
    const bool map = still.frames <= 1 && !still.links.empty();
    html << "<img src=\"" << src << "\" width=\"" << still.width << "\" height=\"" << still.height
         << "\"";
    if (map)
        html << " usemap=\"#oa-places\"";
    html << " alt=\"\">";
    if (map) {
        html << "<map name=\"oa-places\">";
        for (const flash3::Link& link : still.links) {
            html << "<area shape=\"rect\" coords=\"" << link.x0 << "," << link.y0 << "," << link.x1
                 << "," << link.y1 << "\" href=\"" << link.url << "\">";
        }
        html << "</map>";
        html << "<p>This was a Flash movie of one frame. Its places still link.</p>";
    } else {
        html << "<p>This was an animated Flash movie (about "
             << flash3::about_seconds(still.frames, still.rate)
             << " seconds). Flash no longer runs; this is its last frame.</p>";
    }
    return html.str();
}

std::string replace_tagged(
    std::string html, std::string_view open, std::string_view close, const auto& replace
) {
    std::string out;
    size_t from = 0;
    while (from < html.size()) {
        const size_t at = find_ci(html, open, from);
        if (at == std::string::npos) {
            out.append(html, from, std::string::npos);
            break;
        }
        out.append(html, from, at - from);
        const size_t end = find_ci(html, close, at);
        if (end == std::string::npos) {
            out.append(html, at, std::string::npos);
            break;
        }
        const size_t block_end = end + close.size();
        const std::string block = html.substr(at, block_end - at);
        const std::string replaced = replace(block);
        if (replaced.empty())
            out += block;
        else
            out += replaced;
        from = block_end;
    }
    return out;
}

/// The value of a PARAM whose NAME is `name`.
std::string param_value(std::string_view block, std::string_view name) {
    const std::string quoted = "name=\"" + std::string(name) + "\"";
    size_t at = find_ci(block, quoted);
    if (at == std::string_view::npos)
        at = find_ci(block, "name='" + std::string(name) + "'");
    if (at == std::string_view::npos)
        return {};
    const size_t value = find_ci(block, "value=", at);
    if (value == std::string_view::npos)
        return {};
    size_t i = value + 6;
    while (i < block.size() && std::isspace(static_cast<unsigned char>(block[i])) != 0)
        ++i;
    if (i >= block.size())
        return {};
    const char quote = block[i] == '"' || block[i] == '\'' ? block[i++] : 0;
    size_t end = i;
    if (quote != 0) {
        end = block.find(quote, i);
        if (end == std::string_view::npos)
            return {};
    } else {
        while (end < block.size() && std::isspace(static_cast<unsigned char>(block[end])) == 0 &&
               block[end] != '>')
            ++end;
    }
    return std::string(block.substr(i, end - i));
}

std::string attribute(std::string_view block, std::string_view name) {
    const size_t at = find_ci(block, name);
    if (at == std::string_view::npos)
        return {};
    size_t i = at + name.size();
    while (i < block.size() &&
           (block[i] == ' ' || block[i] == '\t' || block[i] == '\n' || block[i] == '\r'))
        ++i;
    if (i >= block.size() || block[i] != '=')
        return {};
    ++i;
    while (i < block.size() && (block[i] == ' ' || block[i] == '\t'))
        ++i;
    if (i >= block.size())
        return {};
    const char quote = block[i] == '"' || block[i] == '\'' ? block[i++] : 0;
    size_t end = i;
    if (quote != 0) {
        end = block.find(quote, i);
        if (end == std::string_view::npos)
            return {};
    } else {
        while (end < block.size() && block[end] != ' ' && block[end] != '>' && block[end] != '\n')
            ++end;
    }
    return std::string(block.substr(i, end - i));
}

std::string trim(std::string text) {
    size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;
    size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    return text.substr(begin, end - begin);
}

std::string applet_markup(std::string_view block) {
    if (find_ci(block, "imagemap_data") == std::string_view::npos &&
        find_ci(block, "JDScrollingImagemap") == std::string_view::npos)
        return {};
    const std::string picture = param_value(block, "imagemap_file_name");
    const std::string data = param_value(block, "imagemap_data");
    int width = 260;
    int height = 207;
    const std::string width_text = attribute(block, "width");
    const std::string height_text = attribute(block, "height");
    if (!width_text.empty())
        width = std::atoi(width_text.c_str());
    if (!height_text.empty())
        height = std::atoi(height_text.c_str());
    if (width <= 0)
        width = 260;
    if (height <= 0)
        height = 207;
    std::ostringstream html;
    html << "<div style=\"width:" << width << "px;height:" << height
         << "px;overflow:auto;\"><img src=\"" << picture
         << "\" usemap=\"#oa-places\" alt=\"\"></div>";
    html << "<map name=\"oa-places\">";
    std::string pending;
    std::stringstream rows(data);
    while (std::getline(rows, pending, ';')) {
        std::vector<std::string> fields;
        std::stringstream piece(pending);
        std::string field;
        while (std::getline(piece, field, ','))
            fields.push_back(trim(field));
        if (fields.size() < 5)
            continue;
        html << "<area shape=\"rect\" coords=\"" << fields[0] << "," << fields[1] << ","
             << fields[2] << "," << fields[3] << "\" href=\"" << fields[4] << "\">";
    }
    html << "</map><p>This map was a Java applet that scrolled; it scrolls here as a plain "
            "picture, and its places still link.</p>";
    return html.str();
}

bool component_equal(const fs::path& left, const fs::path& right) {
    const std::string a = path_spelling(left);
    const std::string b = path_spelling(right);
    if (a.size() != b.size())
        return false;
    for (size_t index = 0; index < a.size(); ++index) {
        const auto one = static_cast<unsigned char>(a[index]);
        const auto other = static_cast<unsigned char>(b[index]);
        if (std::tolower(one) != std::tolower(other))
            return false;
    }
    return true;
}

/// True when `path` is `root` or a file inside it. Each part is compared
/// without regard to case, so `Atlas` and `atlas` are one folder.
bool inside(const fs::path& path, const fs::path& root) {
    const fs::path full = path.lexically_normal();
    const fs::path base = root.lexically_normal();
    auto path_it = full.begin();
    for (auto it = base.begin(); it != base.end(); ++it, ++path_it) {
        if (path_it == full.end() || !component_equal(*path_it, *it))
            return false;
    }
    return true;
}

/// True when both paths name one directory, including a link to it.
bool same_place(const fs::path& left, const fs::path& right) {
    std::error_code left_error;
    std::error_code right_error;
    std::error_code equivalent_error;
    if (fs::exists(left, left_error) && fs::exists(right, right_error) &&
        fs::equivalent(left, right, equivalent_error) && !equivalent_error)
        return true;
    return inside(left, right) && inside(right, left);
}

/// True when `folder` holds anything. A missing folder does not.
bool holds_anything(const fs::path& folder) {
    std::error_code error;
    if (!fs::exists(folder, error))
        return false;
    if (!fs::is_directory(folder, error))
        return true;
    const fs::directory_iterator cursor(folder, error);
    return !error && cursor != fs::directory_iterator();
}

} // namespace

fs::path pages_folder(const fs::path& data_directory) {
    return data_directory / "kingdoms-atlas";
}

OpenKind open_kind(bool phone, bool steam_game_mode) noexcept {
    if (steam_game_mode)
        return OpenKind::game_mode_notice;
    if (phone)
        return OpenKind::web_view;
    return OpenKind::browser;
}

Prepared prepare(
    const fs::path& install_atlas,
    const fs::path& destination,
    std::span<const Replacement> replacements
) {
    Prepared prepared;
    std::error_code error;
    if (!fs::is_directory(install_atlas, error)) {
        prepared.problem = "the Atlas folder is not in this install";
        return prepared;
    }
    fs::path source = fs::weakly_canonical(install_atlas, error);
    if (error)
        source = install_atlas.lexically_normal();
    error.clear();
    fs::path dest = fs::weakly_canonical(destination, error);
    if (error)
        dest = destination.lexically_normal();
    error.clear();
    if (same_place(dest, source) || inside(dest, source) || inside(source, dest)) {
        prepared.problem = "the converted Atlas must stay outside the game folder";
        return prepared;
    }
    const std::string stamp = fingerprint(source, replacements);
    const fs::path stamp_path = dest / "oa-atlas-stamp.txt";
    if (fs::is_regular_file(dest / "index.html", error) && fs::is_regular_file(stamp_path, error)) {
        const std::string previous = read_file(stamp_path, prepared.problem);
        if (previous == stamp) {
            prepared.ok = true;
            prepared.index = dest / "index.html";
            prepared.problem.clear();
            return prepared;
        }
    }
    prepared.problem.clear();
    error.clear();
    if (fs::exists(dest, error)) {
        error.clear();
        if (!fs::is_regular_file(stamp_path, error)) {
            if (holds_anything(dest)) {
                prepared.problem = "that folder is not a converted Atlas";
                return prepared;
            }
        } else {
            fs::remove_all(dest, error);
            if (error) {
                prepared.problem = "cannot replace " + path_spelling(dest);
                return prepared;
            }
        }
    }
    error.clear();
    fs::create_directories(dest, error);
    if (error) {
        prepared.problem = "cannot create " + path_spelling(dest);
        return prepared;
    }
    for (fs::recursive_directory_iterator
             it(source, fs::directory_options::skip_permission_denied, error),
         end;
         it != end;
         it.increment(error)) {
        if (error) {
            prepared.problem = "cannot read the Atlas folder";
            return prepared;
        }
        const fs::path rel = fs::relative(it->path(), source, error);
        if (error || rel.empty() || skipped_name(it->path()))
            continue;
        const fs::path to = dest / rel;
        if (it->is_directory(error)) {
            fs::create_directories(to, error);
            continue;
        }
        if (!it->is_regular_file(error))
            continue;
        fs::create_directories(to.parent_path(), error);
        const Replacement* const replacement = replacement_for(replacements, rel);
        const fs::path& from = replacement != nullptr ? replacement->file : it->path();
        fs::copy_file(from, to, fs::copy_options::overwrite_existing, error);
        if (error) {
            prepared.problem = "cannot copy " + path_spelling(rel);
            return prepared;
        }
    }

    std::vector<fs::path> pages;
    for (fs::recursive_directory_iterator
             it(dest, fs::directory_options::skip_permission_denied, error),
         end;
         it != end;
         it.increment(error)) {
        if (error || !it->is_regular_file(error))
            continue;
        const std::string ext = lower_copy(path_spelling(it->path().extension()));
        if (ext == ".html" || ext == ".htm")
            pages.push_back(it->path());
    }
    for (const fs::path& html_path : pages) {
        std::string html = strip_scripts(read_file(html_path, prepared.problem));
        if (!prepared.problem.empty())
            return prepared;
        html = replace_tagged(html, "<applet", "</applet>", [](const std::string& block) {
            return applet_markup(block);
        });
        html = replace_tagged(html, "<object", "</object>", [&](const std::string& block) {
            const std::string ref = swf_reference(block);
            if (ref.empty())
                return std::string{};
            const fs::path movie =
                (source / fs::relative(html_path.parent_path(), dest) / ref).lexically_normal();
            if (!inside(movie, source))
                return std::string{};
            std::ifstream movie_in(movie, std::ios::binary);
            if (!movie_in) {
                prepared.problem = "cannot read " + ref;
                return std::string{};
            }
            std::vector<uint8_t> bytes;
            bytes.assign(
                std::istreambuf_iterator<char>(movie_in), std::istreambuf_iterator<char>()
            );
            const flash3::Still still = flash3::draw_last_frame(bytes);
            if (!still.ok) {
                prepared.problem = "cannot draw " + ref;
                return std::string{};
            }
            const std::string picture = png_name(ref);
            const fs::path png_path = (html_path.parent_path() / picture).lexically_normal();
            if (!write_png(png_path, still, prepared.problem))
                return std::string{};
            return still_markup(still, picture);
        });
        if (!prepared.problem.empty())
            return prepared;
        // The install's pages are in Windows-1252 and a replacement is UTF-8. The mark at the
        // start is what a browser believes, whatever character set the page names.
        constexpr std::string_view utf8_mark = "\xEF\xBB\xBF";
        if (replacement_for(replacements, fs::relative(html_path, dest, error)) != nullptr &&
            !html.starts_with(utf8_mark))
            html.insert(0, utf8_mark);
        if (!write_file(html_path, html, prepared.problem))
            return prepared;
    }
    if (!write_file(stamp_path, stamp, prepared.problem))
        return prepared;
    prepared.ok = true;
    prepared.rewritten = true;
    prepared.index = dest / "index.html";
    return prepared;
}

} // namespace oa::formats::atlas
