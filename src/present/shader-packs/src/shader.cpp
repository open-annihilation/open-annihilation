// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads oashader.yaml and checks a shader's source against the standard's
// interface, line by line, before any compiler sees it.

#include "oa/present/shader_packs.hpp"
#include "oa/present/shader_packs/compile.hpp"

#include "oa/formats/content_needs.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/formats/oamut/shared.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::shader_packs {
namespace {

namespace oamod = oa::formats::oamod;
namespace oamut = oa::formats::oamut;
namespace shared = oa::formats::oamut::shared;

/// The keys a manifest may hold.
constexpr std::array<std::string_view, 13> manifest_keys{
    "oashader",
    "id",
    "name",
    "version",
    "author",
    "licence",
    "description",
    "stage",
    "draws",
    "source",
    "inputs",
    "supportedGames",
    "requiredExpansions",
};

/// The keys a manifest must hold.
constexpr std::array<std::string_view, 8> required_keys{
    "oashader",
    "id",
    "name",
    "version",
    "author",
    "licence",
    "stage",
    "source",
};

/// The `draws` words, in Draws order.
constexpr std::array<std::string_view, 4> draws_words{"all", "cloaked", "damaged", "unfinished"};

/// The directives a source may use.
constexpr std::array<std::string_view, 8> allowed_directives{
    "define",
    "undef",
    "if",
    "ifdef",
    "ifndef",
    "elif",
    "else",
    "endif",
};

/// Qualifiers that would declare an input or output of the stage: the
/// engine declares every one.
constexpr std::array<std::string_view, 6> refused_qualifiers{
    "layout",
    "uniform",
    "buffer",
    "shared",
    "attribute",
    "varying",
};

/// The built-in names a source may read.
constexpr std::array<std::string_view, 2> allowed_builtins{"gl_FragCoord", "gl_FrontFacing"};

/// The function every unit shader defines.
constexpr std::string_view entry_function = "oa_unit_colour";

/// What a name macro writes in place of its use.
enum class NameMacro : uint8_t { name, side, tag };

/// The name macros, in NameMacro order.
constexpr std::array<std::string_view, 3> name_macros{"OA_NAME", "OA_SIDE", "OA_TAG"};

/// Makes the first problem of a list into one line.
///
/// @param problems the problems; at least one
/// @return `oashader.yaml:LINE: KEY: WHY`
std::string first_problem(const std::vector<oamut::Problem>& problems) {
    const oamut::Problem& problem = problems.front();
    std::string line = std::string(manifest_file) + ":" + std::to_string(problem.line) + ": ";
    if (!problem.key.empty())
        line += problem.key + ": ";
    return line + problem.message;
}

/// Reads a short text field: a string of 1 to `most` bytes with no control
/// character, except line feeds where allowed.
///
/// @return the text, or none after adding a problem
std::optional<std::string> read_text(
    const oamod::Node& node,
    std::string_view key,
    std::size_t most,
    bool line_feeds,
    std::vector<oamut::Problem>& problems
) {
    if (node.kind != oamod::NodeKind::string || node.text.empty() || node.text.size() > most ||
        shared::has_control(node.text, line_feeds)) {
        shared::add_problem(
            problems,
            node.position,
            std::string(key),
            std::string(key) + " must be text of 1 to " + std::to_string(most) + " bytes" +
                (line_feeds ? "" : " on one line")
        );
        return std::nullopt;
    }
    return node.text;
}

/// Tells whether a name inside a macro is made of the bytes a unit's name,
/// side or category is made of.
bool macro_name(std::string_view text) noexcept {
    if (text.empty() || text.size() > most_id_bytes)
        return false;
    return std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '-';
    });
}

/// Folds ASCII letters to lower case.
std::string lower(std::string_view text) {
    std::string folded(text);
    for (char& c : folded)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return folded;
}

/// Writes a word as a GLSL unsigned literal.
std::string literal(uint32_t value) {
    std::array<char, 16> text{};
    std::snprintf(text.data(), text.size(), "0x%08Xu", value);
    return text.data();
}

bool identifier_start(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool identifier_part(char c) noexcept {
    return identifier_start(c) || (c >= '0' && c <= '9');
}

/// Finds the input a GLSL name belongs to.
///
/// @return the input, or none for a name no input brings
std::optional<Input> input_of(std::string_view name) noexcept {
    for (const InputName& input : input_names)
        if (input.first == name || (!input.second.empty() && input.second == name))
            return input.input;
    return std::nullopt;
}

/// Reads a whole file into bytes, refusing one larger than `most`.
///
/// @return false with `error` set when it cannot be read
bool read_file(
    const std::filesystem::path& path,
    std::string_view name,
    std::size_t most,
    std::vector<uint8_t>& bytes,
    std::string& error
) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = std::string(name) + ": the file is missing";
        return false;
    }
    bytes.clear();
    for (std::istreambuf_iterator<char> at{in}, end; at != end; ++at) {
        if (bytes.size() >= most) {
            error = std::string(name) + ": the file is larger than " +
                    std::to_string(most / 1024u) + " KiB";
            return false;
        }
        bytes.push_back(static_cast<uint8_t>(*at));
    }
    return true;
}

} // namespace

uint32_t name_number(std::string_view name) noexcept {
    constexpr uint32_t offset_basis = 0x811c9dc5U;
    constexpr uint32_t prime = 0x01000193U;
    uint32_t hash = offset_basis;
    for (char c : name) {
        const auto byte = static_cast<uint8_t>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        hash = (hash ^ byte) * prime;
    }
    return hash;
}

std::string_view draws_word(Draws draws) noexcept {
    return draws_words[static_cast<std::size_t>(draws)];
}

bool read_manifest(std::span<const uint8_t> bytes, Manifest& manifest, std::string& error) {
    oamod::Node root;
    oamod::ReadError read_error{};
    if (!oamod::read_document(
            bytes, root, read_error, oamod::ReadLimits{most_manifest_bytes, most_manifest_values}
        )) {
        const uint32_t line = read_error.position.line == 0 ? 1 : read_error.position.line;
        error = std::string(manifest_file) + ":" + std::to_string(line) + ": " +
                oamod::rule_message(read_error.rule);
        return false;
    }
    std::vector<oamut::Problem> problems;
    if (root.kind != oamod::NodeKind::mapping) {
        error = std::string(manifest_file) + ":1: the manifest must be a mapping";
        return false;
    }
    for (const oamod::Node& entry : root.children)
        if (entry.key.kind != oamod::KeyKind::string ||
            std::find(manifest_keys.begin(), manifest_keys.end(), entry.key.text) ==
                manifest_keys.end())
            shared::add_problem(
                problems,
                entry.position,
                entry.key.text,
                entry.key.text + " is not a key of " + std::string(manifest_file)
            );
    for (std::string_view key : required_keys)
        if (oamod::find_entry(root, key) == nullptr)
            shared::add_problem(problems, root.position, std::string(key), "the key is required");
    Manifest read;
    namespace needs = oa::formats::content_needs;
    needs::ContentNeeds content;
    std::vector<oamod::KeyProblem> issues;
    needs::read_content_needs(
        root, nullptr, needs::GamesWhenOmitted::default_game, content, issues
    );
    for (const auto& issue : issues)
        shared::add_problem(problems, issue.position, issue.path, issue.message);
    read.supported_games = std::move(content.supported_games);
    read.required_expansions = std::move(content.required_expansions);
    if (const oamod::Node* format = oamod::find_entry(root, "oashader")) {
        int64_t value = 0;
        if (format->kind != oamod::NodeKind::number ||
            !oamod::integer_value(format->number, value) || value != format_version)
            shared::add_problem(
                problems,
                format->position,
                "oashader",
                "oashader must be " + std::to_string(format_version)
            );
    }
    if (const oamod::Node* id = oamod::find_entry(root, "id")) {
        if (id->kind != oamod::NodeKind::string || !oamut::mutator_id(id->text))
            shared::add_problem(
                problems, id->position, "id", "id must be lower-case kebab-case of 1 to 64 bytes"
            );
        else
            read.id = id->text;
    }
    if (const oamod::Node* name = oamod::find_entry(root, "name"))
        read.name = read_text(*name, "name", most_id_bytes, false, problems).value_or("");
    if (const oamod::Node* version = oamod::find_entry(root, "version")) {
        if (version->kind != oamod::NodeKind::string || !oamut::parse_version(version->text))
            shared::add_problem(
                problems,
                version->position,
                "version",
                "version must be a version in quotes, such as \"1.0\""
            );
        else
            read.version = version->text;
    }
    if (const oamod::Node* author = oamod::find_entry(root, "author")) {
        oamut::Author held;
        shared::read_author(*author, held, problems);
        read.author = held.name;
        read.author_email = held.email;
    }
    if (const oamod::Node* licence = oamod::find_entry(root, "licence"))
        read.licence = read_text(*licence, "licence", most_text_bytes, true, problems).value_or("");
    if (const oamod::Node* description = oamod::find_entry(root, "description"))
        read.description =
            read_text(*description, "description", most_text_bytes, true, problems).value_or("");
    if (const oamod::Node* stage = oamod::find_entry(root, "stage")) {
        if (stage->kind != oamod::NodeKind::string || stage->text != "unit")
            shared::add_problem(problems, stage->position, "stage", "stage must be unit");
        else
            read.stage = Stage::unit;
    }
    if (const oamod::Node* draws = oamod::find_entry(root, "draws")) {
        const auto found = draws->kind == oamod::NodeKind::string
                               ? std::find(draws_words.begin(), draws_words.end(), draws->text)
                               : draws_words.end();
        if (found == draws_words.end())
            shared::add_problem(
                problems,
                draws->position,
                "draws",
                "draws must be all, cloaked, damaged or unfinished"
            );
        else
            read.draws = static_cast<Draws>(found - draws_words.begin());
    }
    if (const oamod::Node* source = oamod::find_entry(root, "source")) {
        // The source sits beside the manifest: a file name, not a path.
        const bool name_ok = source->kind == oamod::NodeKind::string && source->text.size() > 5 &&
                             source->text.size() <= most_id_bytes &&
                             source->text.compare(source->text.size() - 5, 5, ".glsl") == 0 &&
                             std::all_of(
                                 source->text.begin(),
                                 source->text.end(),
                                 [](char c) {
                                     return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                                            c == '-' || c == '_' || c == '.';
                                 }
                             ) &&
                             source->text.front() != '.';
        if (!name_ok)
            shared::add_problem(
                problems,
                source->position,
                "source",
                "source must be a lower-case file name beside the manifest, ending in .glsl"
            );
        else
            read.source = source->text;
    }
    if (const oamod::Node* inputs = oamod::find_entry(root, "inputs")) {
        if (inputs->kind != oamod::NodeKind::sequence || inputs->children.empty()) {
            shared::add_problem(
                problems,
                inputs->position,
                "inputs",
                "inputs must be a list of inputs; leave the key out for none"
            );
        } else {
            for (const oamod::Node& item : inputs->children) {
                const auto found = std::find_if(
                    input_names.begin(), input_names.end(), [&](const InputName& input) {
                        return item.kind == oamod::NodeKind::string && input.word == item.text;
                    }
                );
                if (found == input_names.end()) {
                    shared::add_problem(
                        problems,
                        item.position,
                        "inputs",
                        "'" + item.text + "' is not an input the standard defines"
                    );
                    continue;
                }
                const uint32_t bit = input_bit(found->input);
                if ((read.inputs & bit) != 0)
                    shared::add_problem(
                        problems, item.position, "inputs", "'" + item.text + "' is listed twice"
                    );
                read.inputs |= bit;
            }
        }
    }
    if (!problems.empty()) {
        std::stable_sort(
            problems.begin(),
            problems.end(),
            [](const oamut::Problem& left, const oamut::Problem& right) {
                return left.line < right.line;
            }
        );
        error = first_problem(problems);
        return false;
    }
    manifest = std::move(read);
    return true;
}

bool check_source(
    const Manifest& manifest, std::span<const uint8_t> text, Shader& shader, std::string& error
) {
    const std::string& file = manifest.source;
    if (text.empty()) {
        error = file + ":1: the source is empty";
        return false;
    }
    if (text.size() > most_source_bytes) {
        error = file + ":1: the source is larger than " +
                std::to_string(most_source_bytes / 1024u) + " KiB";
        return false;
    }
    const auto refuse = [&](uint32_t line, const std::string& why) {
        error = file + ":" + std::to_string(line) + ": " + why;
        return false;
    };
    std::string out;
    out.reserve(text.size());
    std::vector<std::string> tags;
    bool entry_found = false;
    bool in_block_comment = false;
    uint32_t block_comment_line = 0;
    int32_t paren_depth = 0;
    uint32_t line = 1;
    std::size_t at = 0;
    bool line_start = true;
    const auto byte = [&](std::size_t index) {
        return index < text.size() ? static_cast<char>(text[index]) : '\0';
    };
    while (at < text.size()) {
        const char c = byte(at);
        const auto value = static_cast<uint8_t>(c);
        if (value >= 0x80 || (value < 0x20 && c != '\t' && c != '\n' && c != '\r') ||
            value == 0x7f) {
            std::array<char, 8> shown{};
            std::snprintf(shown.data(), shown.size(), "0x%02X", value);
            return refuse(line, std::string("byte ") + shown.data() + " is not printable ASCII");
        }
        if (c == '\n') {
            out.push_back(c);
            ++line;
            ++at;
            line_start = true;
            continue;
        }
        if (in_block_comment) {
            if (c == '*' && byte(at + 1) == '/') {
                out += "*/";
                at += 2;
                in_block_comment = false;
            } else {
                out.push_back(c);
                ++at;
            }
            continue;
        }
        if (c == '/' && byte(at + 1) == '/') {
            while (at < text.size() && byte(at) != '\n') {
                const auto comment = static_cast<uint8_t>(byte(at));
                if (comment >= 0x80 || (comment < 0x20 && byte(at) != '\t' && byte(at) != '\r'))
                    return refuse(line, "a comment holds a byte that is not printable ASCII");
                out.push_back(byte(at));
                ++at;
            }
            continue;
        }
        if (c == '/' && byte(at + 1) == '*') {
            in_block_comment = true;
            block_comment_line = line;
            out += "/*";
            at += 2;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            out.push_back(c);
            ++at;
            continue;
        }
        if (c == '#' && byte(at + 1) == '#')
            return refuse(line, "## cannot join words in a shader");
        if (c == '#' && line_start) {
            std::size_t word = at + 1;
            while (byte(word) == ' ' || byte(word) == '\t')
                ++word;
            std::size_t end = word;
            while (identifier_part(byte(end)))
                ++end;
            const std::string directive(
                reinterpret_cast<const char*>(text.data()) + word, end - word
            );
            if (std::find(allowed_directives.begin(), allowed_directives.end(), directive) ==
                allowed_directives.end())
                return refuse(
                    line,
                    "#" + directive +
                        " is not allowed: the engine writes the version and every directive "
                        "but #define, #undef and the #if family"
                );
            out.append(reinterpret_cast<const char*>(text.data()) + at, end - at);
            at = end;
            line_start = false;
            continue;
        }
        line_start = false;
        if (c == '(') {
            ++paren_depth;
        } else if (c == ')') {
            paren_depth = std::max(0, paren_depth - 1);
        } else if (c == ';' || c == '{' || c == '}') {
            paren_depth = 0;
        }
        if (!identifier_start(c)) {
            out.push_back(c);
            ++at;
            continue;
        }
        std::size_t end = at;
        while (identifier_part(byte(end)))
            ++end;
        const std::string_view name(reinterpret_cast<const char*>(text.data()) + at, end - at);
        const auto macro = std::find(name_macros.begin(), name_macros.end(), name);
        if (macro != name_macros.end()) {
            std::size_t open = end;
            while (byte(open) == ' ' || byte(open) == '\t')
                ++open;
            std::size_t first = open + 1;
            while (byte(first) == ' ' || byte(first) == '\t')
                ++first;
            std::size_t last = first;
            while (identifier_part(byte(last)) || byte(last) == '-')
                ++last;
            std::size_t close = last;
            while (byte(close) == ' ' || byte(close) == '\t')
                ++close;
            const std::string_view inside(
                reinterpret_cast<const char*>(text.data()) + first, last - first
            );
            if (byte(open) != '(' || byte(close) != ')' || !macro_name(inside))
                return refuse(
                    line,
                    std::string(name) +
                        " takes one name of letters, digits, '_' and '-', such as " +
                        std::string(name) + "(armcom)"
                );
            const auto kind = static_cast<NameMacro>(macro - name_macros.begin());
            if (kind == NameMacro::tag) {
                const std::string tag = lower(inside);
                auto found = std::find(tags.begin(), tags.end(), tag);
                if (found == tags.end()) {
                    if (tags.size() >= most_tags)
                        return refuse(
                            line, "OA_TAG names more than " + std::to_string(most_tags) + " tags"
                        );
                    tags.push_back(tag);
                    found = tags.end() - 1;
                }
                out += literal(uint32_t{1} << static_cast<uint32_t>(found - tags.begin()));
            } else {
                out += literal(name_number(inside));
            }
            at = close + 1;
            continue;
        }
        if (std::find(refused_qualifiers.begin(), refused_qualifiers.end(), name) !=
            refused_qualifiers.end())
            return refuse(
                line,
                "'" + std::string(name) +
                    "' is not allowed: the engine declares every input and output"
            );
        if ((name == "in" || name == "out" || name == "inout") && paren_depth == 0)
            return refuse(
                line,
                "'" + std::string(name) +
                    "' declares an input or output of the stage, which the engine declares"
            );
        if (name.starts_with("gl_") &&
            std::find(allowed_builtins.begin(), allowed_builtins.end(), name) ==
                allowed_builtins.end())
            return refuse(
                line,
                "'" + std::string(name) +
                    "' is not allowed: a shader reads gl_FragCoord and gl_FrontFacing alone"
            );
        if (name.starts_with("oa_") || name.starts_with("OA_")) {
            if (name == entry_function) {
                entry_found = true;
            } else if (const std::optional<Input> input = input_of(name)) {
                if ((manifest.inputs & input_bit(*input)) == 0)
                    return refuse(
                        line,
                        "'" + std::string(name) + "' reads the input " +
                            std::string(input_names[static_cast<std::size_t>(*input)].word) +
                            ", which inputs does not list"
                    );
            } else {
                return refuse(
                    line, "'" + std::string(name) + "' is not a name the standard defines"
                );
            }
        }
        out.append(name);
        at = end;
    }
    if (in_block_comment)
        return refuse(block_comment_line, "a comment that starts here is not closed");
    if (!entry_found)
        return refuse(1, "the source does not define oa_unit_colour");
    shader.manifest = manifest;
    shader.source = std::move(out);
    shader.tags = std::move(tags);
    return true;
}

bool load_shader_folder(
    const std::filesystem::path& folder,
    Shader& shader,
    std::string& error,
    std::string_view playing_id
) {
    std::vector<uint8_t> bytes;
    if (!read_file(
            folder / platform::path_from_utf8(manifest_file),
            manifest_file,
            most_manifest_bytes,
            bytes,
            error
        ))
        return false;
    Manifest manifest;
    if (!read_manifest(bytes, manifest, error))
        return false;
    if (!playing_id.empty() &&
        !formats::content_needs::package_game_refusal(manifest.supported_games, playing_id)
             .empty()) {
        error.clear();
        return false;
    }
    if (!read_file(
            folder / platform::path_from_utf8(manifest.source),
            manifest.source,
            most_source_bytes,
            bytes,
            error
        ))
        return false;
    Shader checked;
    if (!check_source(manifest, bytes, checked, error) ||
        (compiler_built() && !check_unit_interface(checked, error)))
        return false;
    shader = std::move(checked);
    return true;
}

} // namespace oa::present::shader_packs
