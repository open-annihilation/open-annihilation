// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The oagfx kind's own rules: its manifest, the files a graphics pack may
// hold, the size of each texture, model and shader, the engine it needs,
// what a folder of Graphics holds, and where a pack installs. Nothing is
// written. A pack does not change what network play compares.

#include "files.hpp"
#include "visual_package.hpp"

#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/content_bundles/content_needs.hpp"
#include "oa/formats/gltf.hpp"
#include "oa/formats/graphics_pack.hpp"
#include "oa/formats/graphics_pack/model_surfaces.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <cstdint>
#include <exception>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef OA_ENGINE_VERSION
#error                                                                                             \
    "OA_ENGINE_VERSION names this build's version, which a graphics pack's engine requirement is checked against"
#endif

namespace oa::app::package_install::oagfx {

namespace fs = std::filesystem;
namespace packs = oa::formats::graphics_pack;
namespace engine = oa::formats::oamod;

namespace {

/// The most bytes of an origin record read to recognise the player's own changes.
constexpr std::size_t origin_most_bytes = 4096;

/// The release this build is, parsed once from OA_ENGINE_VERSION.
///
/// @return that release; 0.0.0 when the macro is not a version
engine::EngineVersion this_build_version() {
    static const engine::EngineVersion version = [] {
        if (const std::optional<engine::EngineVersion> parsed =
                engine::parse_engine_version(OA_ENGINE_VERSION))
            return *parsed;
        return engine::EngineVersion{};
    }();
    return version;
}

/// Returns a problem.
///
/// @param refusal why
/// @param subject what it names
/// @param detail English, for the log and, where it is the whole sentence, the player
/// @return the problem
Problem problem_of(Refusal refusal, std::string subject = {}, std::string detail = {}) {
    Problem problem{};
    problem.refusal = refusal;
    problem.subject = std::move(subject);
    problem.detail = std::move(detail);
    return problem;
}

/// Tells whether a folder holds the incoming pack, at any version.
///
/// @param held what the folder holds
/// @param incoming the pack
/// @return true when it holds that id
bool holds(const InstalledPackage& held, const Incoming& incoming) noexcept {
    return held.kind == FolderKind::package && held.id == incoming.id;
}

/// Returns what a folder holds, through the hooks.
///
/// @param hooks the hooks
/// @param folder the folder's name
/// @return what it holds; missing without a hook
InstalledPackage look(const FolderHooks& hooks, std::string_view folder) {
    return hooks.look != nullptr ? hooks.look(hooks.context, folder) : InstalledPackage{};
}

/// Returns what a folder's .backup holds, through the hooks.
///
/// @param hooks the hooks
/// @param folder the folder's name
/// @return what it holds; nothing without a hook
std::optional<InstalledPackage> backup_of(const FolderHooks& hooks, std::string_view folder) {
    return hooks.backup_of != nullptr ? hooks.backup_of(hooks.context, folder) : std::nullopt;
}

/// Tells whether a packaged name is a folder.
///
/// @param name the name
/// @return true when it ends in '/'
bool directory_name(std::string_view name) noexcept {
    return !name.empty() && name.back() == '/';
}

/// Finds a packaged file whose name is the same archive path.
///
/// @param package the package
/// @param want the path the manifest names
/// @return the file; null when the package does not hold it
const PackagedFile* packaged_named(const Package& package, std::string_view want) {
    for (const PackagedFile& file : package.files) {
        if (directory_name(file.name))
            continue;
        if (packs::archive_names_equal(file.name, want))
            return &file;
    }
    return nullptr;
}

/// Finds the shader folder a packaged file belongs to: its `oashader.yaml`,
/// or a `.glsl` file directly inside it.
///
/// @param manifest the manifest
/// @param name the packaged name
/// @return the folder, or null when the file is in none
const std::string* shader_file(const packs::Manifest& manifest, std::string_view name) {
    const std::size_t slash = name.rfind('/');
    if (slash == std::string_view::npos)
        return nullptr;
    const std::string_view folder = name.substr(0, slash);
    const std::string_view leaf = name.substr(slash + 1);
    constexpr std::string_view source_extension = ".glsl";
    const bool shader_leaf =
        packs::archive_names_equal(leaf, "oashader.yaml") ||
        (leaf.size() > source_extension.size() &&
         packs::archive_names_equal(
             leaf.substr(leaf.size() - source_extension.size()), source_extension
         ));
    if (!shader_leaf)
        return nullptr;
    for (const std::string& listed : manifest.shaders)
        if (packs::archive_names_equal(folder, listed))
            return &listed;
    return nullptr;
}

/// Tells whether a packaged file is one the manifest names.
///
/// The manifest itself, each asset file, and in each shader folder its
/// `oashader.yaml` and `.glsl` files beside it are allowed. A note or any
/// other file is not.
///
/// @param manifest the manifest
/// @param name the packaged name
/// @return true when the pack may hold it
bool allowed_file(const packs::Manifest& manifest, std::string_view name) {
    if (packs::archive_names_equal(name, packs::manifest_file))
        return true;
    if (shader_file(manifest, name) != nullptr)
        return true;
    for (const packs::Asset& asset : manifest.assets)
        if (packs::archive_names_equal(name, asset.file))
            return true;
    return false;
}

/// Refuses a file the pack names and does not hold at the size asked.
///
/// @param declared the name the manifest wrote
/// @param detail what the log records
/// @return the refusal
Problem missing_named(std::string declared, std::string detail) {
    return problem_of(Refusal::missing_entry, std::move(declared), std::move(detail));
}

/// Reads one packaged file, at most `most` bytes, through the context.
///
/// The name passed is the name the archive stored, so the reader's case
/// fold finds it after archive_names_equal has matched a different spelling.
///
/// @param context the reader
/// @param stored the archive's name for the file
/// @param most the most bytes to read
/// @param[out] bytes the file, when it was read
/// @return what the reader returned
EntryRead read_stored(
    const ManifestContext& context,
    std::string_view stored,
    uint64_t most,
    std::vector<uint8_t>& bytes
) {
    return context.read_entry(context.reader, stored, most, bytes);
}

/// Checks one texture is exactly width times height times the format's bytes.
///
/// A larger file comes back unreadable, because the reader is asked for only
/// the expected count. The log names that count.
///
/// @param context the reader
/// @param held the packaged file
/// @param asset the texture the manifest names
/// @param[out] problem the refusal
/// @return true when the file is that size
bool texture_sized(
    const ManifestContext& context,
    const PackagedFile& held,
    const packs::Asset& asset,
    Problem& problem
) {
    const uint64_t expected = static_cast<uint64_t>(asset.width) *
                              static_cast<uint64_t>(asset.height) *
                              static_cast<uint64_t>(packs::bytes_per_pixel_of(asset.format));
    std::vector<uint8_t> bytes;
    const EntryRead read = read_stored(context, held.name, expected, bytes);
    if (read != EntryRead::read || bytes.size() != expected) {
        problem = missing_named(asset.file, "expected " + std::to_string(expected) + " bytes");
        return false;
    }
    return true;
}

/// Checks one file is present, not empty, and at most `most` bytes.
///
/// @param context the reader
/// @param held the packaged file
/// @param declared the name the manifest wrote
/// @param most the most bytes it may hold
/// @param[out] bytes the file, when it was read
/// @param[out] problem the refusal
/// @return true when the file is within that bound
bool bounded_file(
    const ManifestContext& context,
    const PackagedFile& held,
    std::string_view declared,
    uint64_t most,
    std::vector<uint8_t>& bytes,
    Problem& problem
) {
    const EntryRead read = read_stored(context, held.name, most, bytes);
    if (read != EntryRead::read || bytes.empty()) {
        problem = missing_named(
            std::string(declared),
            read == EntryRead::unreadable ? "larger than the pack may hold" : "missing or empty"
        );
        return false;
    }
    return true;
}

/// Checks a model has what its surfaces and its kept pieces ask of it. A
/// model with neither is not read here.
///
/// @param asset the model the manifest names
/// @param bytes the model's file
/// @param[out] problem the refusal, naming the file and the material or the
///     piece
/// @return true when the model can be drawn with its surfaces and its kept
///         pieces
bool surfaces_fit(const packs::Asset& asset, std::span<const uint8_t> bytes, Problem& problem) {
    if (asset.surfaces.empty() && asset.kept_pieces.empty())
        return true;
    const auto document = oa::formats::gltf::load_binary(
        bytes,
        asset.surfaces.empty() ? oa::formats::gltf::Detail::shape
                               : oa::formats::gltf::Detail::surfaces
    );
    std::string why = document.ok() ? packs::model_surface_problem(asset.surfaces, *document.value)
                                    : std::string("cannot be read: ") + document.error.message;
    if (why.empty() && document.ok())
        why = packs::model_kept_piece_problem(asset.kept_pieces, *document.value);
    if (why.empty())
        return true;
    problem = problem_of(Refusal::unfit, {}, "The model " + asset.file + " " + why + ".");
    return false;
}

/// Checks the files a pack may hold, and their sizes when a reader is set.
///
/// @param manifest the manifest
/// @param context the reader; sizes are checked only when read_entry is set
/// @param package the package
/// @param[out] problem the refusal
/// @return true when every file is one the manifest names and each named file is present
bool check_files(
    const packs::Manifest& manifest,
    const ManifestContext& context,
    const Package& package,
    Problem& problem
) {
    for (const PackagedFile& file : package.files) {
        if (directory_name(file.name))
            continue;
        if (!allowed_file(manifest, file.name)) {
            problem = problem_of(Refusal::outside_layout, file.name);
            return false;
        }
    }
    for (const packs::Asset& asset : manifest.assets) {
        const PackagedFile* held = packaged_named(package, asset.file);
        if (held == nullptr) {
            problem = missing_named(asset.file, "missing");
            return false;
        }
        if (context.read_entry == nullptr)
            continue;
        if (asset.role == packs::AssetRole::model) {
            std::vector<uint8_t> bytes;
            if (!bounded_file(context, *held, asset.file, most_model_bytes, bytes, problem) ||
                !surfaces_fit(asset, bytes, problem))
                return false;
        } else if (!texture_sized(context, *held, asset, problem)) {
            return false;
        }
    }
    // A shader folder's files are bounded here; a missing or broken shader
    // is passed over alone when the pack is drawn, with a line in the log.
    if (context.read_entry == nullptr)
        return true;
    for (const PackagedFile& file : package.files) {
        if (shader_file(manifest, file.name) == nullptr)
            continue;
        std::vector<uint8_t> bytes;
        if (!bounded_file(context, file, file.name, most_shader_bytes, bytes, problem))
            return false;
    }
    return true;
}

/// The sentence for an engine requirement this build does not meet.
///
/// @param range the requirement
/// @return the wording a map pack uses for the same check
std::string unmet_engine(const engine::EngineRange& range) {
    return "needs Open Annihilation " + engine::describe_engine_range(range) +
           "; this is Open Annihilation " + engine::engine_version_text(this_build_version());
}

/// Tells whether a folder's name is kept for the player's own changes.
///
/// @param folder the folder
/// @return true when the name starts with own-
bool own_folder_name(const fs::path& folder) {
    const std::string name = detail::utf8_of(folder.filename());
    return name.starts_with("own-");
}

/// Tells whether a folder's origin record says the player's own changes.
///
/// The installer's origin reader knows only file and catalogue, so an own
/// record looks like no record there. This reads the record itself.
///
/// @param folder the folder
/// @return true when the record says origin: own
bool origin_says_own(const fs::path& folder) {
    const auto found = entry_without_case(folder, ".oa-origin.yaml");
    if (!found)
        return false;
    std::ifstream in(*found, std::ios::binary);
    if (!in)
        return false;
    std::vector<uint8_t> bytes;
    for (std::istreambuf_iterator<char> at{in}, end; at != end && bytes.size() <= origin_most_bytes;
         ++at)
        bytes.push_back(static_cast<uint8_t>(*at));
    if (bytes.size() > origin_most_bytes)
        return false;
    engine::Node root;
    engine::ReadError read_error{};
    if (!engine::read_document(bytes, root, read_error) || root.kind != engine::NodeKind::mapping)
        return false;
    const engine::Node* origin = engine::find_entry(root, "origin");
    return origin != nullptr && origin->kind == engine::NodeKind::string && origin->text == "own";
}

/// A plan that refuses the target and leaves it as it is.
///
/// @param incoming the pack
/// @param hooks what the folder holds
/// @return the refusal
InstallPlan refuse_target(const Incoming& incoming, const FolderHooks& hooks) {
    InstallPlan plan{};
    plan.kind = PlanKind::refuse;
    plan.refusal = Refusal::not_a_pack;
    plan.target = incoming.id;
    plan.installed = look(hooks, incoming.id);
    return plan;
}

} // namespace

bool read_manifest(
    std::span<const uint8_t> manifest_bytes,
    const ManifestContext& context,
    Package& package,
    Problem& problem
) {
    packs::Manifest manifest;
    std::vector<packs::Problem> problems;
    if (!packs::read_manifest(manifest_bytes, manifest, problems)) {
        problem = problem_of(Refusal::manifest_errors);
        for (const packs::Problem& one : problems)
            problem.lines.push_back(packs::describe(one));
        return false;
    }
    if (manifest.id.starts_with("own-")) {
        problem = problem_of(Refusal::reserved_id, manifest.id);
        return false;
    }
    if (windows_device_name(manifest.id)) {
        problem = problem_of(Refusal::reserved_id, manifest.id);
        return false;
    }
    package.incoming.id = manifest.id;
    package.incoming.name = manifest.name;
    package.incoming.version = oa::formats::oamut::version_text(manifest.version);
    package.incoming.revision = 0;

    if (!check_files(manifest, context, package, problem))
        return false;

    if (!manifest.requires_engine.empty()) {
        const std::optional<engine::EngineRange> range =
            engine::parse_engine_range(manifest.requires_engine);
        if (!range || !engine::engine_range_met(*range, this_build_version())) {
            problem = problem_of(
                Refusal::engine_unmet,
                manifest.requires_engine,
                range ? unmet_engine(*range) : std::string("Its engine requirement cannot be read.")
            );
            return false;
        }
    }
    // A list left out was stored as totala. Installing a pack that does not
    // name the game being played is refused with the sentence the other
    // kinds use. Packing and checking are not that install: they leave the
    // question of which game is in play unasked, and still refuse a missing
    // file, a stray file, a picture of the wrong size and a bad manifest.
    const bool any_game = context.options != nullptr && context.options->graphics_any_game;
    if (!any_game) {
        const auto* game =
            context.options != nullptr ? oa::platform::find_game(context.options->game) : nullptr;
        const std::string for_other_game = oa::data::content_bundles::package_game_refusal(
            manifest.supported_games, game ? game->id : oa::platform::game_in_play().id
        );
        if (!for_other_game.empty()) {
            problem = problem_of(Refusal::unfit, {}, for_other_game);
            return false;
        }
    }
    return true;
}

InstalledPackage read_installed(const fs::path& folder) {
    return detail::read_visual_folder(
        folder, packs::manifest_file, engine::max_input_bytes, [](std::span<const uint8_t> bytes) {
            packs::Manifest manifest;
            std::vector<packs::Problem> problems;
            if (!packs::read_manifest(bytes, manifest, problems))
                return InstalledPackage{};
            InstalledPackage installed{};
            installed.kind = FolderKind::package;
            installed.id = manifest.id;
            installed.name = manifest.name;
            installed.version = oa::formats::oamut::version_text(manifest.version);
            installed.revision = 0;
            installed.author = manifest.author.name;
            installed.description = manifest.description;
            installed.supported_games = manifest.supported_games;
            return installed;
        }
    );
}

std::optional<InstalledPackage> read_backup(const fs::path& folder) {
    return detail::read_visual_backup(folder, read_installed);
}

InstallPlan plan_install(const Incoming& incoming, const FolderHooks& hooks) {
    // No package takes an id kept for the player's own changes. The folder,
    // when there is one, is left as it is.
    if (incoming.id.starts_with("own-"))
        return refuse_target(incoming, hooks);
    const std::string target = incoming.id;
    const InstalledPackage at_target = look(hooks, target);
    if (at_target.kind == FolderKind::missing) {
        InstallPlan plan{};
        plan.target = target;
        // A file the player opened asks before a new folder is made. The
        // Install button answers alongside, which the runtime installs into
        // `alongside`; that folder is this id, and it is missing.
        if (incoming.origin.kind == OriginKind::catalogue) {
            plan.kind = PlanKind::install;
            return plan;
        }
        plan.kind = PlanKind::ask_install;
        plan.alongside = target;
        return plan;
    }
    if (!holds(at_target, incoming)) {
        InstallPlan plan{};
        plan.kind = PlanKind::refuse;
        plan.refusal = Refusal::not_a_pack;
        plan.target = target;
        plan.installed = at_target;
        return plan;
    }
    const bool incoming_catalogue = incoming.origin.kind == OriginKind::catalogue;
    const bool held_catalogue =
        at_target.origin.has_value() && at_target.origin->kind == OriginKind::catalogue;
    if (incoming_catalogue && held_catalogue &&
        at_target.origin->registry == incoming.origin.registry) {
        InstallPlan plan{};
        plan.kind = PlanKind::install;
        plan.replacing = true;
        plan.target = target;
        plan.installed = at_target;
        plan.backup = backup_of(hooks, target);
        return plan;
    }
    if (incoming_catalogue && held_catalogue) {
        InstallPlan plan{};
        plan.kind = PlanKind::ask_version;
        plan.target = target;
        plan.installed = at_target;
        plan.backup = backup_of(hooks, target);
        return plan;
    }
    if (at_target.version == incoming.version) {
        InstallPlan plan{};
        plan.kind = PlanKind::ask_reinstall;
        plan.target = target;
        plan.installed = at_target;
        plan.backup = backup_of(hooks, target);
        return plan;
    }
    InstallPlan plan{};
    plan.kind = PlanKind::ask_update;
    plan.target = target;
    plan.installed = at_target;
    plan.backup = backup_of(hooks, target);
    return plan;
}

} // namespace oa::app::package_install::oagfx

namespace oa::app::package_install::detail {

namespace fs = std::filesystem;

InstalledPackage read_visual_folder(
    const fs::path& folder,
    std::string_view name,
    std::size_t limit,
    InstalledPackage (*decode)(std::span<const uint8_t>)
) {
    InstalledPackage installed{};
    try {
        std::error_code error;
        const fs::file_status status = fs::symlink_status(folder, error);
        if (error || !fs::exists(status))
            return installed;
        installed.kind = FolderKind::other;
        if (is_link_or_junction(folder) || !fs::is_directory(status))
            return installed;
        // A folder the player keeps for their own changes is never a package,
        // even when its manifest would otherwise read.
        if (oagfx::own_folder_name(folder) || oagfx::origin_says_own(folder))
            return installed;
        const auto found = entry_without_case(folder, name);
        // Graphics packs may link their manifest. A standalone shader must own its files.
        const bool allow_link = name == oa::formats::graphics_pack::manifest_file;
        if (found && (allow_link || !is_link_or_junction(*found)) && fs::is_regular_file(*found)) {
            std::ifstream in(*found, std::ios::binary);
            std::vector<uint8_t> bytes;
            for (std::istreambuf_iterator<char> at{in}, end; at != end && bytes.size() <= limit;
                 ++at)
                bytes.push_back(static_cast<uint8_t>(*at));
            if (!bytes.empty() && bytes.size() <= limit) {
                const auto decoded = decode(bytes);
                if (!decoded.id.empty())
                    return decoded;
            }
        }
        // Empty folders alone, as a file sync can bring back after an
        // uninstall, hold nothing of the player's: the folder is free, and
        // an install removes them first.
        if (detail::holds_only_empty_folders(folder))
            return InstalledPackage{};
        return installed;
    } catch (const std::exception&) {
        return installed;
    }
}

std::optional<InstalledPackage>
read_visual_backup(const fs::path& folder, InstalledPackage (*read)(const fs::path&)) {
    try {
        const auto kept = entry_without_case(folder, backup_folder_name);
        if (!kept)
            return std::nullopt;
        InstalledPackage backup = read(*kept);
        if (backup.kind == FolderKind::missing)
            return std::nullopt;
        const InstalledPackage own = read(folder);
        if (backup.kind == FolderKind::package &&
            (own.kind != FolderKind::package || own.id != backup.id))
            backup.kind = FolderKind::other;
        return backup;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

} // namespace oa::app::package_install::detail
