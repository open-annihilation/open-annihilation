// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads one installed brain and turns a level and options into the spec a
// seat is opened with. The installer's own entries are passed over by the
// game's rules.

#include "oa/app/brain_package.hpp"

#include "oa/base/sha256.hpp"
#include "oa/base/text.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace oabrain = oa::formats::oabrain;
namespace oamod = oa::formats::oamod;
namespace oamut = oa::formats::oamut;

constexpr std::string_view origin_file_name = ".oa-origin.yaml";

/// Tells whether a name at the top of an installed brain's folder is the
/// installer's own: its origin record or its `.backup`, matched without ASCII
/// case as the installer matches them.
bool installer_entry(std::string_view name) noexcept {
    return oa::base::text::iequals(name, origin_file_name) ||
           oa::base::text::iequals(name, oa::backup_folder_name);
}

/// Lists a package folder's files, in byte order of the path.
///
/// @param folder the package folder
/// @param policy the game's sentences and rules
/// @param[out] paths package paths, separators `/`
/// @param[out] error the sentence, when this returns false
/// @return true when every entry may be read
bool listed_paths(
    const fs::path& folder,
    const PackagePolicy& policy,
    std::vector<std::string>& paths,
    std::string& error
) {
    paths.clear();
    std::error_code exists;
    if ((policy.refuse_folder_link && fs::is_symlink(folder, exists)) ||
        !fs::is_directory(folder, exists)) {
        error = policy.missing;
        return false;
    }
    uintmax_t total = 0;
    try {
        const fs::recursive_directory_iterator end;
        fs::recursive_directory_iterator cursor{folder};
        for (; cursor != end; ++cursor) {
            const fs::directory_entry& entry = *cursor;
            if (policy.installer_entries && cursor.depth() == 0 &&
                installer_entry(oa::platform::path_to_utf8(entry.path().filename()))) {
                cursor.disable_recursion_pending();
                continue;
            }
            std::error_code status_error;
            const fs::file_status status = entry.symlink_status(status_error);
            if (status_error) {
                error = policy.unreadable;
                return false;
            }
            if (fs::is_symlink(status)) {
                error = policy.link;
                return false;
            }
            if (fs::is_directory(status))
                continue;
            if (!fs::is_regular_file(status)) {
                if (policy.not_regular.empty())
                    continue;
                error = policy.not_regular;
                return false;
            }
            if (policy.origin_anywhere && entry.path().filename() == origin_file_name)
                continue;
            std::error_code relative_error;
            const fs::path relative = fs::relative(entry.path(), folder, relative_error);
            if (relative_error) {
                error = policy.unreadable;
                return false;
            }
            const std::string generic = oa::platform::path_to_generic_utf8(relative);
            if (generic.empty() || generic == ".." || generic.starts_with("../") ||
                (policy.refuse_colon && generic.find(':') != std::string::npos)) {
                error = policy.outside_path;
                return false;
            }
            std::error_code size_error;
            const uintmax_t size = entry.file_size(size_error);
            if (size_error) {
                error = policy.unreadable;
                return false;
            }
            if (size > installed_package_bytes || total > installed_package_bytes - size) {
                error = policy.too_large;
                return false;
            }
            total += size;
            paths.push_back(generic);
        }
    } catch (const std::exception&) {
        paths.clear();
        error = policy.unreadable;
        return false;
    }
    std::sort(paths.begin(), paths.end());
    return true;
}

/// Returns how a seat stores an option of a manifest type.
oa::sim::brains::OptionKind kind_of(oamut::OptionType type) {
    if (type == oamut::OptionType::number)
        return oa::sim::brains::OptionKind::number;
    if (type == oamut::OptionType::choice)
        return oa::sim::brains::OptionKind::choice;
    return oa::sim::brains::OptionKind::toggle;
}

/// Tells whether a number is a whole count of steps from the minimum.
bool lies_on_step(
    const oamod::Number& value, const oamod::Number& minimum, const oamod::Number& step
) {
    int64_t value_i = 0;
    int64_t minimum_i = 0;
    int64_t step_i = 0;
    if (oamod::integer_value(value, value_i) && oamod::integer_value(minimum, minimum_i) &&
        oamod::integer_value(step, step_i) && step_i > 0)
        return (value_i - minimum_i) % step_i == 0;
    const double step_count = oamod::number_to_double(step);
    if (step_count == 0.0)
        return false;
    const double taken =
        (oamod::number_to_double(value) - oamod::number_to_double(minimum)) / step_count;
    const double nearest = std::round(taken);
    return std::fabs(taken - nearest) <= 1e-8;
}

/// Finds a manifest option by id, or null.
const oamut::Option* option_named(const oabrain::Manifest& manifest, std::string_view id) {
    for (const oamut::Option& option : manifest.options) {
        if (option.id == id)
            return &option;
    }
    return nullptr;
}

/// Finds the last text the player gave an option, and tells whether there was one.
bool player_text(
    std::span<const std::pair<std::string, std::string>> options,
    std::string_view id,
    std::string& text
) {
    bool found = false;
    for (const auto& named : options) {
        if (named.first == id) {
            found = true;
            text = named.second;
        }
    }
    return found;
}

/// Stores a player's text as an option's value, or refuses it with a sentence.
bool apply_text(
    const oamut::Option& option, std::string_view text, ResolvedOption& made, std::string& error
) {
    if (option.type == oamut::OptionType::toggle) {
        if (text != "true" && text != "false") {
            error = option.id + ": " + std::string(text) + " is not true or false";
            return false;
        }
        made.toggle = text == "true";
        made.text.clear();
        return true;
    }
    if (option.type == oamut::OptionType::choice) {
        oamod::Number parsed{};
        const bool parsed_ok = oamod::parse_number(text, parsed) == oamod::NumberStatus::ok;
        for (const oamut::ChoiceValue& listed : option.values) {
            const bool matches =
                listed.number
                    ? parsed_ok && oamod::compare_numbers(parsed, listed.number_value) == 0
                    : listed.text == text;
            if (!matches)
                continue;
            if (listed.number) {
                made.number = oamod::number_to_double(listed.number_value);
                made.text.clear();
            } else {
                made.text = listed.text;
                made.number = 0.0;
            }
            return true;
        }
        std::string listed_text;
        for (const oamut::ChoiceValue& listed : option.values) {
            if (!listed_text.empty())
                listed_text += ", ";
            listed_text += listed.text;
        }
        error = option.id + ": " + std::string(text) + " is not one of " + listed_text;
        return false;
    }
    oamod::Number parsed{};
    if (oamod::parse_number(text, parsed) != oamod::NumberStatus::ok) {
        error = option.id + ": " + std::string(text) + " is not a number";
        return false;
    }
    if (oamod::compare_numbers(parsed, option.minimum) < 0 ||
        oamod::compare_numbers(parsed, option.maximum) > 0) {
        error = option.id + ": " + std::string(text) + " is outside " +
                oamod::canonical_number_text(option.minimum) + " to " +
                oamod::canonical_number_text(option.maximum);
        return false;
    }
    if (!lies_on_step(parsed, option.minimum, option.step)) {
        error = option.id + ": " + std::string(text) + " does not lie on a step of " +
                oamod::canonical_number_text(option.step) + " from " +
                oamod::canonical_number_text(option.minimum);
        return false;
    }
    made.number = oamod::number_to_double(parsed);
    made.text.clear();
    return true;
}

/// Stores the manifest's default as an option's value.
void apply_default(const oamut::Option& option, ResolvedOption& made) {
    made.kind = kind_of(option.type);
    made.toggle = false;
    made.number = 0.0;
    made.text.clear();
    if (option.type == oamut::OptionType::toggle) {
        made.toggle = option.toggle_default;
        return;
    }
    if (option.type == oamut::OptionType::number) {
        made.number = oamod::number_to_double(option.number_default);
        return;
    }
    if (option.values.empty())
        return;
    const std::size_t index =
        option.default_index < option.values.size() ? option.default_index : 0;
    const oamut::ChoiceValue& listed = option.values[index];
    if (listed.number) {
        made.number = oamod::number_to_double(listed.number_value);
        return;
    }
    made.text = listed.text;
}

/// Holds one network to its file in the package.
///
/// @param installed the brain
/// @param network the network the manifest names
/// @param stated the digest the manifest states
/// @param[out] error the sentence, when this returns false
/// @return true when the file is there and its digest is `stated`
bool network_file_matches(
    const InstalledBrain& installed,
    const oabrain::Network& network,
    const oa::base::sha256::Digest& stated,
    std::string& error
) {
    const auto held =
        std::find_if(installed.files.begin(), installed.files.end(), [&](const auto& file) {
            return file.first == network.file;
        });
    if (held == installed.files.end()) {
        error = network.file + " is not among the package files";
        return false;
    }
    if (oa::base::sha256::digest_of(held->second) != stated) {
        error = network.file + " does not match its sha256 in oabrain.yaml";
        return false;
    }
    return true;
}

} // namespace

bool read_exact(
    const fs::path& path,
    std::string_view unreadable,
    std::vector<uint8_t>& bytes,
    std::string& error
) {
    bytes.clear();
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = unreadable;
        return false;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff length = in.tellg();
    if (length < 0) {
        error = unreadable;
        return false;
    }
    in.seekg(0, std::ios::beg);
    bytes.resize(static_cast<std::size_t>(length));
    if (length > 0) {
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(length));
        if (!in) {
            bytes.clear();
            error = unreadable;
            return false;
        }
    }
    return true;
}

bool read_package_manifest(
    std::span<const uint8_t> bytes, oabrain::Manifest& manifest, std::string& error
) {
    std::vector<oabrain::Problem> problems;
    if (oabrain::read_manifest(bytes, manifest, problems))
        return true;
    error =
        problems.empty() ? "oabrain.yaml could not be read" : oabrain::describe(problems.front());
    return false;
}

bool package_may_hold(
    std::string_view path, const oabrain::Manifest& manifest, std::string& error
) {
    if (oabrain::file_role(path, manifest) != oabrain::FileRole::outside)
        return true;
    error = std::string(path) + " is not a file a brain may hold";
    return false;
}

std::optional<InstalledBrain>
read_brain_package(const fs::path& folder, const PackagePolicy& policy, std::string& error) {
    std::vector<std::string> paths;
    if (!listed_paths(folder, policy, paths, error))
        return std::nullopt;

    const auto manifest_at =
        std::find(paths.begin(), paths.end(), std::string(oabrain::manifest_file));
    if (manifest_at == paths.end()) {
        error = "oabrain.yaml is missing";
        return std::nullopt;
    }
    std::vector<uint8_t> manifest_bytes;
    if (!read_exact(
            folder / oa::platform::path_from_utf8(*manifest_at),
            policy.unreadable,
            manifest_bytes,
            error
        ))
        return std::nullopt;
    InstalledBrain installed;
    installed.folder = folder;
    if (!read_package_manifest(manifest_bytes, installed.manifest, error))
        return std::nullopt;
    if (!policy.expected_id.empty() && installed.manifest.id != policy.expected_id) {
        error = "the manifest id does not match the folder";
        return std::nullopt;
    }

    installed.files.reserve(paths.size());
    for (const std::string& path : paths) {
        if (!package_may_hold(path, installed.manifest, error))
            return std::nullopt;
        std::vector<uint8_t> bytes;
        if (!read_exact(
                folder / oa::platform::path_from_utf8(path), policy.unreadable, bytes, error
            ))
            return std::nullopt;
        installed.files.emplace_back(path, std::move(bytes));
    }
    return installed;
}

bool resolve_package_seat(
    const InstalledBrain& installed,
    std::string_view level,
    std::span<const std::pair<std::string, std::string>> options,
    bool check_network_files,
    ResolvedSeat& out,
    std::string& error
) {
    for (const auto& named : options) {
        if (named.first.empty()) {
            error = "an option has no id";
            return false;
        }
        if (option_named(installed.manifest, named.first) == nullptr) {
            error = "unknown option " + named.first;
            return false;
        }
    }

    const oabrain::Level* chosen = nullptr;
    if (level.empty()) {
        if (installed.manifest.levels.empty()) {
            error = "the brain has no level";
            return false;
        }
        chosen = &installed.manifest.levels.front();
    } else {
        chosen = oabrain::find_level(installed.manifest, level);
        if (chosen == nullptr) {
            error = "unknown level " + std::string(level);
            return false;
        }
    }

    ResolvedSeat resolved;
    resolved.level = chosen->id;
    resolved.manifest_difficulty = chosen->difficulty;
    resolved.version = oamut::version_text(installed.manifest.version);
    resolved.full_awareness = installed.manifest.full_awareness;
    resolved.options.reserve(installed.manifest.options.size());
    for (const oamut::Option& option : installed.manifest.options) {
        ResolvedOption made;
        made.id = option.id;
        apply_default(option, made);
        std::string text;
        if (player_text(options, option.id, text) && !apply_text(option, text, made, error))
            return false;
        resolved.options.push_back(std::move(made));
    }
    resolved.networks.reserve(installed.manifest.networks.size());
    for (const oabrain::Network& network : installed.manifest.networks) {
        const auto stated = oa::base::sha256::parse_hex(network.sha256);
        if (!stated) {
            error = "networks." + network.id + ".sha256 is not a digest";
            return false;
        }
        if (check_network_files && !network_file_matches(installed, network, *stated, error))
            return false;
        resolved.networks.push_back({network.id, network.file, network.sha256});
    }
    out = std::move(resolved);
    return true;
}

oa::sim::brains::SeatSpec seat_spec(
    uint8_t player,
    const InstalledBrain& installed,
    const ResolvedSeat& resolved,
    std::vector<oa::sim::brains::PackageFile>& files,
    std::vector<oa::sim::brains::OptionValue>& options,
    std::vector<oa::sim::brains::NetworkFile>& networks
) {
    files.clear();
    options.clear();
    networks.clear();
    files.reserve(installed.files.size());
    for (const auto& held : installed.files)
        files.push_back({held.first, held.second});
    options.reserve(resolved.options.size());
    for (const ResolvedOption& option : resolved.options)
        options.push_back({option.id, option.kind, option.toggle, option.number, option.text});
    networks.reserve(resolved.networks.size());
    for (const ResolvedNetwork& network : resolved.networks) {
        oa::base::sha256::Digest digest{};
        if (const auto parsed = oa::base::sha256::parse_hex(network.sha256))
            digest = *parsed;
        networks.push_back({network.id, network.path, digest});
    }

    oa::sim::brains::SeatSpec spec;
    spec.player = player;
    spec.id = installed.manifest.id;
    spec.name = installed.manifest.name;
    spec.version = resolved.version;
    spec.entry = installed.manifest.entry;
    spec.level = resolved.level;
    spec.difficulty = resolved.difficulty;
    spec.full_awareness = resolved.full_awareness;
    spec.options = options;
    spec.files = files;
    spec.networks = networks;
    spec.bank = oa::data::script_host::Bank{
        oa::data::script_host::default_tick_allowance,
        oa::data::script_host::default_bank_ticks,
        oa::data::script_host::default_call_time_limit
    };
    return spec;
}

} // namespace oa::app
