// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms mod and a Kingdoms map pack, opened from the library: installed
// into the player's folder, played, switched off, hidden while Total
// Annihilation is the game, shown again when Kingdoms is, then removed.
// The menu's Library lists the same sections. Nothing writes the Total
// Annihilation mod folder. An installed mutator, brain and key layout carry
// their facts for the base game in play and the mod being played. An install,
// an update, a roll back and an uninstall go on while another program holds
// the files, and one held too long changes nothing and can be tried again.

#include "held_files.hpp"

#include "oa/app/content/library.hpp"
#include "oa/app/content/package_changes.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/kingdoms_start.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/formats/zip.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/screen.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace {

namespace content = oa::app::content;
namespace fs = std::filesystem;
namespace install = oa::app::package_install;
namespace lib = oa::ui::library;
namespace pack = oa::data::map_pack;
namespace kit = oa::ui::kit;
namespace zip = oa::formats::zip;

/// The mod's id, the one its manifest names.
constexpr std::string_view kModId = "tak-ridge";
/// The map pack's id.
constexpr std::string_view kPackId = "tak-ridge-maps";
/// The preference a Total Annihilation mod folder is stored under.
constexpr std::string_view kModDirectory = "open-annihilation.mod-directory";

/// A scratch folder removed when the test ends.
class Scratch {
  public:

    Scratch() : path_(oa::test::make_scratch_directory("oa-library-packages-")) {}

    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /// The folder.
    ///
    /// @return its path
    [[nodiscard]] const fs::path& path() const { return path_; }

  private:

    fs::path path_;
};

/// Restores the process's working directory when it is destroyed.
class WorkingDirectory {
  public:

    /// Changes the working directory.
    ///
    /// @param next the directory to use until this is destroyed
    explicit WorkingDirectory(const fs::path& next) : previous_(fs::current_path()) {
        fs::current_path(next);
    }

    ~WorkingDirectory() {
        std::error_code ignored;
        fs::current_path(previous_, ignored);
    }

    WorkingDirectory(const WorkingDirectory&) = delete;
    WorkingDirectory& operator=(const WorkingDirectory&) = delete;

  private:

    fs::path previous_;
};

/// The player's folder and the mod this process is playing.
struct Hold {
    fs::path user{};
    fs::path played{};
};

/// Returns a text as bytes.
///
/// @param text the text
/// @return its bytes
std::vector<uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

/// Returns the text of a file.
///
/// @param file the file
/// @return its text; empty when it cannot be read
std::string text_of(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Writes a stored archive.
///
/// @param file where it goes
/// @param pieces its files, name then bytes
void write_zip(
    const fs::path& file, const std::vector<std::pair<std::string, std::vector<uint8_t>>>& pieces
) {
    std::vector<zip::NewEntry> entries;
    entries.reserve(pieces.size());
    for (const auto& piece : pieces)
        entries.push_back({piece.first, piece.second});
    std::vector<uint8_t> archive;
    zip::ZipError error{};
    OA_CHECK(zip::write_archive(entries, archive, error));
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(
        reinterpret_cast<const char*>(archive.data()), static_cast<std::streamsize>(archive.size())
    );
    OA_CHECK(static_cast<bool>(out));
}

/// A Kingdoms mod at one version. The profile names tak-30bb and Kingdoms.
///
/// @param version the profile's version
/// @return the profile's text
std::string mod_text_at(std::string_view version) {
    return "oamod: 1\n"
           "id: tak-ridge\n"
           "name: Tak Ridge\n"
           "version: \"" +
           std::string(version) +
           "\"\n"
           "description: A Kingdoms mod the library installs.\n"
           "requires: {base: tak-30bb, catalogue: 1}\n"
           "supportedGames: [\"kingdoms\"]\n"
           "author: {name: unknown}\n"
           "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n";
}

/// A Kingdoms mod whose profile names tak-30bb and Kingdoms.
///
/// @return the profile's text
std::string mod_text() {
    return mod_text_at("1.0");
}

/// A graphics pack the library lists beside the mods. The text is the small
/// manifest the graphics-pack checks already accept.
///
/// @param version the pack version
/// @return the manifest's text
std::string gfx_text(std::string_view version = "1.0") {
    return "oagfx: 1\n"
           "id: example-units\n"
           "name: Example units\n"
           "version: \"" +
           std::string(version) +
           "\"\n"
           "author:\n"
           "  name: The Open Annihilation Authors\n"
           "licence: Original work.\n";
}

/// A Total Annihilation mod. Resolved for Kingdoms, the profile refuses it.
///
/// @return the profile's text
std::string ta_text() {
    return "oamod: 1\n"
           "id: ta-plain\n"
           "name: Ta Plain\n"
           "version: \"1.0\"\n"
           "description: A Total Annihilation mod the library installs.\n"
           "requires: {base: ta-3.1c, catalogue: 1}\n"
           "supportedGames: [\"totala\"]\n"
           "author: {name: unknown}\n"
           "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n";
}

/// A Kingdoms map pack with one map.
///
/// @return the pack's manifest
pack::Manifest map_manifest() {
    pack::Manifest manifest;
    manifest.format = pack::format_version;
    manifest.id = std::string(kPackId);
    manifest.name = "Tak Ridge Maps";
    manifest.version = "1.0";
    manifest.author = {"unknown", {}};
    manifest.packaging = {1, "2026-10-04", "Open Annihilation"};
    manifest.requires_base = "tak-30bb";
    manifest.supported_games = {"kingdoms"};
    if (!oa::platform::kingdoms().expansions.empty())
        manifest.required_expansions = {std::string(oa::platform::kingdoms().expansions[0].id)};
    pack::MapEntry map;
    map.stem = "ridge";
    map.title = "Ridge";
    map.players = 2;
    map.size = "4x4";
    map.files = {"maps/ridge.ota", "maps/ridge.tnt"};
    manifest.maps.push_back(std::move(map));
    return manifest;
}

/// Marks Kingdoms or Total Annihilation as the game being played.
///
/// @param[in,out] inputs the Library's inputs
/// @param kingdoms Kingdoms when true
void play(lib::Inputs& inputs, bool kingdoms) {
    auto& totala = inputs.games.rows[static_cast<std::size_t>(lib::GameSlot::totala)];
    auto& tak = inputs.games.rows[static_cast<std::size_t>(lib::GameSlot::kingdoms)];
    totala.playing = !kingdoms;
    totala.installed = true;
    totala.version = "3.1c";
    tak.playing = kingdoms;
    tak.installed = true;
    tak.version = "v4.0BB";
}

/// What a game says of itself to the Library: the id packages name it by.
///
/// @param kingdoms Kingdoms when true
/// @return the facts, with no mod played
oa::app::LibraryFacts game_facts(bool kingdoms) {
    oa::app::LibraryFacts facts;
    facts.base_game = kingdoms ? "tak-30bb" : "ta-3.1c";
    return facts;
}

/// Tells whether a visible row has a key.
///
/// @param library the Library
/// @param key the package key
/// @return true when that row is showing
bool shows(const lib::Library& library, std::string_view key) {
    for (const std::size_t index : library.visible)
        if (index < library.entries.size() && library.entries[index].id.key == key)
            return true;
    return false;
}

/// Reads the player's folder again and shows one tab.
///
/// @param[in,out] library the Library
/// @param hold the player's folder and the mod being played
/// @param tab the tab
/// @param kingdoms the game being played
void reload(lib::Library& library, const Hold& hold, lib::Tab tab, bool kingdoms) {
    lib::Inputs inputs = library.inputs;
    play(inputs, kingdoms);
    const std::string problems =
        content::fill_library_packages(inputs, hold.user, hold.played, {}, game_facts(kingdoms));
    if (!problems.empty())
        std::fprintf(stderr, "%s\n", problems.c_str());
    OA_CHECK(problems.empty());
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, tab);
}

/// Tells whether a removed package left its discard folder behind.
///
/// @param root the player's folder
/// @return true when a name contains discard
bool mentions_discard(const fs::path& root) {
    std::error_code error;
    if (!fs::exists(root, error))
        return false;
    for (fs::recursive_directory_iterator at(root, error), end; !error && at != end;
         at.increment(error)) {
        if (at->path().filename().string().find("discard") != std::string::npos)
            return true;
    }
    return false;
}

/// Tells whether any file under a folder holds the Total Annihilation mod key.
///
/// @param root the folder
/// @return true when one does
bool mentions_mod_directory(const fs::path& root) {
    std::error_code error;
    if (!fs::exists(root, error))
        return false;
    for (fs::recursive_directory_iterator at(root, error), end; !error && at != end;
         at.increment(error)) {
        if (!at->is_regular_file())
            continue;
        if (text_of(at->path()).find(kModDirectory) != std::string::npos)
            return true;
    }
    return false;
}

/// The Library names the package sections of either game.
///
/// @param hold the player's folder
void expect_menu_tabs(const Hold& hold) {
    const oa::ui::frontend_renderer::TextFont empty;
    const kit::Fonts fonts{empty, empty, {}, {}};
    kit::Frame frame;
    frame.area = {0, 0, 640, 480};
    for (const bool kingdoms : {true, false}) {
        lib::Library library;
        reload(library, hold, lib::Tab::mods, kingdoms);
        OA_CHECK(shows(library, kModId) == kingdoms);
        const kit::DisplayList list = lib::library_layout(library, {}, frame, fonts);
        for (const char* name :
             {"library.tab.mods",
              "library.tab.maps",
              "library.tab.brains",
              "library.tab.mutators",
              "library.tab.languages"})
            OA_CHECK(std::ranges::any_of(list.controls, [name](const kit::Control& control) {
                return control.name == name;
            }));
    }
}

/// Installs, plays, hides, restores and removes the two packages.
void test_packages() {
    Scratch scratch;
    Hold hold;
    hold.user = scratch.path();
    const fs::path mod_file = scratch.path() / "tak-ridge.oamod";
    const fs::path map_file = scratch.path() / "tak-ridge-maps.oamap";
    write_zip(mod_file, {{"oamod.yaml", bytes_of(mod_text())}});
    const pack::Manifest manifest = map_manifest();
    write_zip(
        map_file,
        {{"oamap.yaml", bytes_of(pack::write_manifest(manifest))},
         {"maps/ridge.ota", bytes_of("ota\n")},
         {"maps/ridge.tnt", bytes_of("tnt\n")}}
    );

    install::Origin origin;
    origin.installed = "2000-01-01";
    install::post_package_file(mod_file, origin);
    install::post_package_file(map_file, origin);

    lib::Library library;
    lib::Inputs inputs;
    play(inputs, true);
    const std::string problems =
        content::fill_library_packages(inputs, hold.user, hold.played, {}, {});
    if (!problems.empty())
        std::fprintf(stderr, "%s\n", problems.c_str());
    OA_CHECK(problems.empty());
    if (!problems.empty())
        return;
    bool named = false;
    for (const lib::Installed& row : inputs.installed) {
        if (row.kind == lib::Kind::mod && row.key == kModId) {
            named = true;
            OA_CHECK(row.name == "Tak Ridge");
            OA_CHECK(row.description == "A Kingdoms mod the library installs.");
        }
        if (row.kind == lib::Kind::map_pack && row.key == kPackId &&
            !oa::platform::kingdoms().expansions.empty())
            OA_CHECK(row.required_expansions.size() == 1);
    }
    OA_CHECK(named);
    lib::refresh(library, std::move(inputs));

    const install::PackageKind* mods = install::find_kind("oamod");
    const install::PackageKind* maps = install::find_kind("oamap");
    OA_CHECK(mods != nullptr && maps != nullptr);
    if (mods == nullptr || maps == nullptr)
        return;
    const fs::path mod_folder = hold.user / std::string(mods->root_folder) / std::string(kModId);
    const fs::path map_folder = hold.user / std::string(maps->root_folder) / std::string(kPackId);
    OA_CHECK(fs::is_directory(mod_folder));
    OA_CHECK(fs::is_directory(map_folder));
    OA_CHECK(text_of(mod_folder / "oamod.yaml").find("kingdoms") != std::string::npos);
    OA_CHECK(text_of(map_folder / "oamap.yaml").find("kingdoms") != std::string::npos);

    // Another version of the same mod is a replacement. An install into the
    // folder it already occupies would leave 1.0 where it is.
    const fs::path gfx = hold.user / "Graphics" / "example-units";
    fs::create_directories(gfx);
    {
        std::ofstream out(gfx / "oagfx.yaml");
        out << gfx_text();
        OA_CHECK(static_cast<bool>(out));
    }
    const fs::path next = scratch.path() / "tak-ridge-2.oamod";
    write_zip(next, {{"oamod.yaml", bytes_of(mod_text_at("2.0"))}});
    install::post_package_file(next, origin);
    lib::Inputs updated;
    play(updated, true);
    const std::string replaced =
        content::fill_library_packages(updated, hold.user, hold.played, {}, {});
    if (!replaced.empty())
        std::fprintf(stderr, "%s\n", replaced.c_str());
    OA_CHECK(replaced.empty());
    OA_CHECK(text_of(mod_folder / "oamod.yaml").find("version: \"2.0\"") != std::string::npos);
    // The next replacement drops the kept 1.0 into a discard folder. That
    // folder is removed before the call returns.
    const fs::path third = scratch.path() / "tak-ridge-3.oamod";
    write_zip(third, {{"oamod.yaml", bytes_of(mod_text_at("3.0"))}});
    install::post_package_file(third, origin);
    lib::Inputs replaced_again;
    play(replaced_again, true);
    const std::string third_install =
        content::fill_library_packages(replaced_again, hold.user, hold.played, {}, {});
    if (!third_install.empty())
        std::fprintf(stderr, "%s\n", third_install.c_str());
    OA_CHECK(third_install.empty());
    OA_CHECK(text_of(mod_folder / "oamod.yaml").find("version: \"3.0\"") != std::string::npos);
    bool discard_left = false;
    std::error_code listed;
    for (fs::directory_iterator at(mod_folder.parent_path(), listed), end; !listed && at != end;
         at.increment(listed)) {
        const std::string name = at->path().filename().string();
        discard_left = discard_left || name.find("discard-") != std::string::npos;
    }
    OA_CHECK(!discard_left);
    bool gfx_listed = false;
    for (const lib::Installed& row : updated.installed)
        gfx_listed =
            gfx_listed || (row.kind == lib::Kind::graphics_pack && row.key == "example-units");
    OA_CHECK(gfx_listed);

    lib::set_tab(library, lib::Tab::mods);
    // The installed Kingdoms mod is on the Mods list.
    OA_CHECK(shows(library, kModId) == true);
    lib::set_tab(library, lib::Tab::maps);
    OA_CHECK(shows(library, kPackId));
    bool ridge = false;
    bool sized = false;
    for (const lib::ActiveMap& tile : lib::active_setup(library).maps) {
        ridge = ridge || tile.name == "Ridge";
        sized = sized || (tile.name == "Ridge" && tile.size == "4x4");
    }
    OA_CHECK(ridge);
    OA_CHECK(sized);
    OA_CHECK(!library.inputs.map_packs.empty());
    if (!library.inputs.map_packs.empty() && !library.inputs.map_packs[0].maps.empty()) {
        OA_CHECK(library.inputs.map_packs[0].maps[0].stem == "ridge");
        OA_CHECK(library.inputs.map_packs[0].maps[0].players == 2);
        if (!oa::platform::kingdoms().expansions.empty()) {
            OA_CHECK(library.inputs.map_packs[0].required_expansions.size() == 1);
            if (library.inputs.map_packs[0].required_expansions.size() == 1)
                OA_CHECK(
                    library.inputs.map_packs[0].required_expansions[0] ==
                    oa::platform::kingdoms().expansions[0].id
                );
        }
    }

    const lib::EntryId mod_id{{}, lib::Kind::mod, std::string(kModId)};
    const lib::EntryId pack_id{{}, lib::Kind::map_pack, std::string(kPackId)};
    const lib::EntryId missing{{}, lib::Kind::mod, "missing-mod"};
    OA_CHECK(!content::act_on_library_package(
                  hold.user, hold.played, lib::Action::play_now, library, missing
    )
                  .reload);
    OA_CHECK(
        content::act_on_library_package(
            hold.user, hold.played, lib::Action::play_now, library, mod_id
        )
            .reload
    );
    reload(library, hold, lib::Tab::mods, true);
    const lib::Entry* playing = lib::find_entry(library, mod_id);
    OA_CHECK(playing != nullptr && playing->state == lib::State::playing);

    OA_CHECK(
        content::act_on_library_package(
            hold.user, hold.played, lib::Action::switch_off, library, mod_id
        )
            .reload
    );
    reload(library, hold, lib::Tab::mods, true);
    const lib::Entry* off = lib::find_entry(library, mod_id);
    OA_CHECK(off != nullptr && off->state == lib::State::installed);
    OA_CHECK(hold.played.empty());

    const fs::path ta_file = scratch.path() / "ta-plain.oamod";
    write_zip(ta_file, {{"oamod.yaml", bytes_of(ta_text())}});
    install::post_package_file(ta_file, origin);
    reload(library, hold, lib::Tab::mods, false);
    const fs::path ta_folder = hold.user / std::string(mods->root_folder) / "ta-plain";
    OA_CHECK(fs::is_directory(ta_folder));

    // Kingdoms is playing, so this Total Annihilation profile is refused. The
    // resolver's line names ta-3.1c. An empty refusal would add its own sentence.
    const fs::path broken = scratch.path() / "tak-refused.oamod";
    write_zip(broken, {{"oamod.yaml", bytes_of(ta_text())}});
    install::post_package_file(broken, origin);
    lib::Inputs refused_inputs;
    play(refused_inputs, true);
    const std::string refused =
        content::fill_library_packages(refused_inputs, hold.user, hold.played, {}, {});
    if (refused.find("ta-3.1c") == std::string::npos ||
        refused.find("was not installed") != std::string::npos)
        std::fprintf(stderr, "%s\n", refused.c_str());
    OA_CHECK(refused.find("ta-3.1c") != std::string::npos);
    OA_CHECK(refused.find('\n') != std::string::npos);
    OA_CHECK(refused.find("was not installed") == std::string::npos);
    OA_CHECK(!shows(library, kModId));
    lib::set_tab(library, lib::Tab::maps);
    OA_CHECK(!shows(library, kPackId));
    bool hidden = false;
    for (const lib::ActiveMap& tile : lib::active_setup(library).maps)
        hidden = hidden || tile.name == "Ridge";
    OA_CHECK(!hidden);
    OA_CHECK(fs::is_directory(mod_folder));
    OA_CHECK(fs::is_directory(map_folder));

    reload(library, hold, lib::Tab::mods, true);
    OA_CHECK(shows(library, kModId));
    lib::set_tab(library, lib::Tab::maps);
    OA_CHECK(shows(library, kPackId));

    expect_menu_tabs(hold);

    OA_CHECK(
        content::act_on_library_package(
            hold.user, hold.played, lib::Action::play_now, library, mod_id
        )
            .reload
    );
    OA_CHECK(!hold.played.empty());
    OA_CHECK(
        content::act_on_library_package(
            hold.user, hold.played, lib::Action::uninstall, library, pack_id
        )
            .reload
    );
    OA_CHECK(!hold.played.empty());
    OA_CHECK(!mentions_discard(hold.user));
    // A name the filesystem will not resolve is not the mod's folder.
    // Removing the mod still leaves that path as the one being played.
    const fs::path bad = hold.user / std::string(5000, 'a');
    hold.played = bad;
    OA_CHECK(
        content::act_on_library_package(
            hold.user, hold.played, lib::Action::uninstall, library, mod_id
        )
            .reload
    );
    OA_CHECK(hold.played == bad);
    OA_CHECK(!mentions_discard(hold.user));
    reload(library, hold, lib::Tab::mods, true);
    OA_CHECK(!shows(library, kModId));
    lib::set_tab(library, lib::Tab::maps);
    OA_CHECK(!shows(library, kPackId));
    OA_CHECK(!fs::exists(mod_folder));
    OA_CHECK(!fs::exists(map_folder));
    OA_CHECK(!mentions_mod_directory(hold.user));
}

/// Only a later release of the same catalogue entry can replace a downloaded mod.
void test_catalogue_mod() {
    Scratch scratch;
    const fs::path file = scratch.path() / "ridge.oamod";
    const fs::path user = scratch.path() / "player";
    const fs::path mod = user / "Mods" / "tak-ridge";
    lib::Inputs inputs;
    play(inputs, true);
    install::Origin source;
    source.kind = install::OriginKind::catalogue;
    source.registry = "ridge";
    source.catalogue_id = "tak-ridge";
    source.release = 1;
    const auto offer = [&](std::string_view version) {
        write_zip(file, {{"oamod.yaml", bytes_of(mod_text_at(version))}});
        install::post_package_file(file, source);
        return content::fill_library_packages(inputs, user, {}, scratch.path(), game_facts(true));
    };
    OA_CHECK(offer("1.0").empty());
    source.release = 2;
    source.registry = "elsewhere";
    OA_CHECK(!offer("2.0").empty());
    source.registry = "ridge";
    source.catalogue_id = "other";
    OA_CHECK(!offer("2.0").empty());
    source.catalogue_id = "tak-ridge";
    OA_CHECK(offer("2.0").empty());
    const auto current = install::read_origin(mod);
    const auto previous = install::read_origin(mod / ".backup");
    OA_CHECK(current && current->release == 2 && current->registry == "ridge");
    OA_CHECK(previous && previous->release == 1 && previous->catalogue_id == "tak-ridge");
    OA_CHECK(inputs.installed.size() == 1);
    if (inputs.installed.size() == 1) {
        const auto& row = inputs.installed.front();
        OA_CHECK(row.version == "2.0" && row.kept && row.kept->version == "1.0");
    }
    // Its own registry's copy is no copy from somewhere else.
    for (const int64_t release : {1, 2}) {
        source.release = release;
        OA_CHECK(offer("1.0") == "You already have this version or a later one.");
    }
    source.registry = "elsewhere";
    OA_CHECK(offer("1.0") == "You have a copy from somewhere else. Uninstall it, then try again.");
    std::ofstream(mod / ".backup/oamod.yaml") << ta_text();
    OA_CHECK(
        content::fill_library_packages(inputs, user, {}, scratch.path(), game_facts(true)).empty()
    );
    OA_CHECK(inputs.installed.size() == 1 && !inputs.installed.front().kept);
}

/// Installs and replaces a catalogue pack for each game, then removes it from Graphics.
void test_graphics_releases() {
    Scratch scratch;
    Hold hold{scratch.path(), {}};
    lib::Library library;
    for (const bool kingdoms : {true, false}) {
        const std::string game = kingdoms ? "kingdoms" : "totala";
        const fs::path file = hold.user / "example-units.oagfx";
        install::Origin origin;
        origin.kind = install::OriginKind::catalogue;
        origin.registry = "ridge";
        origin.catalogue_id = "example-units";
        for (const std::string version : {"1.0", "2.0"}) {
            ++origin.release;
            const std::string manifest = gfx_text(version) + "supportedGames: [" + game + "]\n";
            write_zip(file, {{"oagfx.yaml", bytes_of(manifest)}});
            install::post_package_file(file, origin);
            reload(library, hold, lib::Tab::graphics, kingdoms);
            OA_CHECK(library.visible.size() == 1);
            const lib::Entry* row = lib::selected_entry(library);
            OA_CHECK(row && row->installed && row->installed->version == version);
            if (row && row->installed) {
                const auto& kept = row->installed->kept;
                OA_CHECK(version == "1.0" ? !kept : kept && kept->version == "1.0");
            }
            reload(library, hold, lib::Tab::graphics, !kingdoms);
            OA_CHECK(library.visible.empty());
        }
        const auto backup = hold.user / "Graphics/example-units/.backup/oagfx.yaml";
        std::ofstream(backup) << gfx_text() << "supportedGames: ["
                              << (kingdoms ? "totala" : "kingdoms") << "]\n";
        reload(library, hold, lib::Tab::graphics, kingdoms);
        const lib::Entry* row = lib::selected_entry(library);
        OA_CHECK(row && row->id.key == "example-units");
        OA_CHECK(row && row->installed && !row->installed->kept);
        if (row == nullptr)
            return;
        const auto removed = content::act_on_library_package(
            hold.user, hold.played, lib::Action::uninstall, library, row->id
        );
        OA_CHECK(removed.reload && !fs::exists(hold.user / "Graphics" / "example-units"));
        reload(library, hold, lib::Tab::graphics, kingdoms);
        OA_CHECK(library.visible.empty());
    }
}

/// The queue learns what became of a download, and a download does not take
/// the place of a copy the player installed from a file.
void test_download_outcomes() {
    Scratch scratch;
    const Hold hold{scratch.path(), {}};
    const fs::path file = hold.user / "example-units.oagfx";
    const auto installs = [&](std::string_view version, const install::Origin& origin) {
        write_zip(
            file, {{"oagfx.yaml", bytes_of(gfx_text(version) + "supportedGames: [kingdoms]\n")}}
        );
        install::post_package_file(file, origin);
        lib::Inputs inputs;
        play(inputs, true);
        (void)content::fill_library_packages(inputs, hold.user, hold.played, {}, game_facts(true));
        OA_CHECK(inputs.installed.size() == 1);
        return inputs.installed.empty() ? std::string() : inputs.installed.front().version;
    };
    install::Origin download;
    download.kind = install::OriginKind::catalogue;
    download.registry = "ridge";
    download.catalogue_id = "example-units";
    download.release = 1;

    // Those of the tests before.
    (void)install::take_package_outcomes();
    OA_CHECK(installs("1.0", {}) == "1.0");
    OA_CHECK(install::take_package_outcomes().empty());
    OA_CHECK(installs("2.0", download) == "1.0");
    auto told = install::take_package_outcomes();
    OA_CHECK(told.size() == 1);
    if (told.size() == 1) {
        OA_CHECK(
            told[0].file.filename() == file.filename() &&
            told[0].result == install::OutcomeResult::refused
        );
        OA_CHECK(
            told[0].reason == "You have a copy from somewhere else. Uninstall it, then try again."
        );
    }

    fs::remove_all(hold.user / "Graphics");
    OA_CHECK(installs("1.0", download) == "1.0");
    ++download.release;
    OA_CHECK(installs("2.0", download) == "2.0");
    told = install::take_package_outcomes();
    OA_CHECK(told.size() == 2);
    for (const auto& outcome : told)
        OA_CHECK(outcome.result == install::OutcomeResult::installed && outcome.reason.empty());
}

/// A Kingdoms shader shows its manifest details and leaves the list on uninstall.
void test_installed_shader() {
    Scratch scratch;
    Hold hold{scratch.path(), {}};
    const fs::path file = hold.user / "warm-light.oashader";
    write_zip(
        file,
        {{"oashader.yaml",
          bytes_of(
              "oashader: 1\n"
              "id: warm-light\n"
              "name: Warm Light\n"
              "version: \"1.0\"\n"
              "author: {name: Ada}\n"
              "licence: CC0-1.0\n"
              "supportedGames: [kingdoms]\n"
              "stage: unit\n"
              "draws: all\n"
              "source: warm-light.glsl\n"
          )},
         {"warm-light.glsl",
          bytes_of(
              "vec4 oa_unit_colour(vec4 standard) {\n"
              "    return vec4(standard.rgb * vec3(1.0, 0.95, 0.9), standard.a);\n"
              "}\n"
          )}}
    );
    install::post_package_file(file, {});
    lib::Library library;
    reload(library, hold, lib::Tab::updates, true);
    const fs::path folder = hold.user / "Shaders" / "warm-light";
    OA_CHECK(fs::is_regular_file(folder / "warm-light.glsl"));
    lib::set_filter(library, lib::Filter::installed);
    OA_CHECK(shows(library, "warm-light"));
    const auto kind = content::library_kind("oashader");
    OA_CHECK(kind.has_value());
    if (!kind)
        return;
    const lib::EntryId id{{}, *kind, "warm-light"};
    const lib::Entry* entry = lib::find_entry(library, id);
    OA_CHECK(entry && entry->installed && entry->state == lib::State::installed);
    if (!entry || !entry->installed)
        return;
    OA_CHECK(lib::entry_name(*entry) == "Warm Light");
    OA_CHECK(entry->installed->version == "1.0");
    OA_CHECK(lib::byline(*entry) == "by Ada");
    OA_CHECK(entry->installed->supported_games == std::vector<std::string>{"kingdoms"});
    OA_CHECK(entry->installed->folder == folder);
    lib::set_query(library, "light");
    OA_CHECK(shows(library, "warm-light"));
    lib::set_query(library, "cloak");
    OA_CHECK(library.visible.empty());
    lib::set_query(library, {});
    lib::set_tab(library, lib::Tab::mods);
    OA_CHECK(!shows(library, "warm-light"));
    reload(library, hold, lib::Tab::updates, false);
    OA_CHECK(!shows(library, "warm-light"));
    reload(library, hold, lib::Tab::updates, true);
    OA_CHECK(shows(library, "warm-light"));
    const auto result = content::act_on_library_package(
        hold.user, hold.played, lib::Action::uninstall, library, id
    );
    OA_CHECK(result.reload && result.removal && result.removal->removed);
    OA_CHECK(!fs::exists(folder));
    reload(library, hold, lib::Tab::updates, true);
    OA_CHECK(!lib::find_entry(library, id));
}

/// A mutator's manifest that names no game, made for one mod or base game.
///
/// @param id its id
/// @param works_with the id its works-with names
/// @return the manifest's text
std::string mutator_text(std::string_view id, std::string_view works_with) {
    return "oamut: 1\n"
           "id: " +
           std::string(id) +
           "\n"
           "name: \"Range\"\n"
           "version: \"1.0\"\n"
           "author:\n"
           "  name: \"Keep\"\n"
           "tags: [\"gameplay\"]\n"
           "works-with: [\"" +
           std::string(works_with) +
           "\"]\n"
           "layers: [\"units\"]\n";
}

/// A brain's manifest that names no game, made for one mod or base game.
///
/// @param id its id
/// @param works_with the id its works-with names
/// @return the manifest's text
std::string brain_text(std::string_view id, std::string_view works_with) {
    return "oabrain: 1\n"
           "id: " +
           std::string(id) +
           "\n"
           "name: \"Steady\"\n"
           "version: \"1.0\"\n"
           "author:\n"
           "  name: \"Ridge Maker\"\n"
           "description: \"A made-up brain.\"\n"
           "tags: [\"classic\"]\n"
           "works-with: [\"" +
           std::string(works_with) +
           "\"]\n"
           "levels:\n"
           "  - id: steady\n"
           "    name: \"Steady\"\n"
           "    difficulty: easy\n"
           "entry: \"brain.lua\"\n";
}

/// A key layout's manifest, made for one mod or base game.
///
/// @param id its id
/// @param works_with the id its works-with names
/// @return the manifest's text
std::string keys_text(std::string_view id, std::string_view works_with) {
    return "oakeys: 1\n"
           "id: " +
           std::string(id) +
           "\n"
           "name: \"Keys\"\n"
           "version: \"1.0\"\n"
           "author: {name: \"Open Annihilation\"}\n"
           "description: \"Keys for one game.\"\n"
           "tags: [selection]\n"
           "works-with: [\"" +
           std::string(works_with) +
           "\"]\n"
           "base: oa-default\n"
           "bindings:\n"
           "  select.tag-kbot: [J]\n";
}

/// Installs the mutators, the brain and the key layouts the fact checks
/// read, through the inbox, while Kingdoms is the game.
///
/// base-range, base-brain and base-keys are made for tak-30bb, ta-range for
/// ta-3.1c, and ridge-range, ridge-brain and ridge-keys for the mod tak-ridge.
///
/// @param hold the player's folder
void install_fact_packages(const Hold& hold) {
    const std::vector<uint8_t> script = bytes_of("function mutate(ctx)\n  return {}\nend\n");
    const auto post = [&](const std::string& name, std::string manifest_name, std::string text) {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> pieces{
            {std::move(manifest_name), bytes_of(text)}
        };
        if (name.ends_with(".oamut"))
            pieces.emplace_back("mutator.lua", script);
        if (name.ends_with(".oabrain"))
            pieces.emplace_back("brain.lua", bytes_of("return {}\n"));
        const fs::path file = hold.user / name;
        write_zip(file, pieces);
        install::post_package_file(file, {});
    };
    post("base-range.oamut", "oamut.yaml", mutator_text("base-range", "tak-30bb"));
    post("ta-range.oamut", "oamut.yaml", mutator_text("ta-range", "ta-3.1c"));
    post("ridge-range.oamut", "oamut.yaml", mutator_text("ridge-range", "tak-ridge"));
    post("base-brain.oabrain", "oabrain.yaml", brain_text("base-brain", "tak-30bb"));
    post("ridge-brain.oabrain", "oabrain.yaml", brain_text("ridge-brain", "tak-ridge"));
    post("base-keys.oakeys", "oakeys.yaml", keys_text("base-keys", "tak-30bb"));
    post("ridge-keys.oakeys", "oakeys.yaml", keys_text("ridge-keys", "tak-ridge"));
    lib::Inputs inputs;
    play(inputs, true);
    const std::string problems =
        content::fill_library_packages(inputs, hold.user, hold.played, {}, game_facts(true));
    if (!problems.empty())
        std::fprintf(stderr, "%s\n", problems.c_str());
    OA_CHECK(problems.empty());
}

/// Reads the player's folder for one game and the mod it plays, and builds
/// the Library from it.
///
/// @param[out] library the Library
/// @param hold the player's folder
/// @param kingdoms the game being played
/// @param played the mod being played; an empty id for none
void read_for(lib::Library& library, const Hold& hold, bool kingdoms, lib::PlayedMod played) {
    lib::Inputs inputs;
    play(inputs, kingdoms);
    oa::app::LibraryFacts facts = game_facts(kingdoms);
    facts.played = std::move(played);
    const std::string problems =
        content::fill_library_packages(inputs, hold.user, hold.played, {}, facts);
    OA_CHECK(problems.empty());
    lib::refresh(library, std::move(inputs));
    lib::set_tab(library, lib::Tab::updates);
    lib::set_filter(library, lib::Filter::installed);
}

/// Tells whether one installed package is marked not compatible.
///
/// A package the Library does not list fails a check and reads as marked.
///
/// @param library the Library
/// @param kind the package's kind
/// @param key its key
/// @return the mark
bool marked(const lib::Library& library, lib::Kind kind, std::string_view key) {
    const lib::Entry* entry = lib::find_entry(library, lib::EntryId{{}, kind, std::string(key)});
    OA_CHECK(entry != nullptr && entry->installed != nullptr);
    return entry == nullptr || entry->not_compatible;
}

/// An installed mutator that names no game is listed while Kingdoms is the
/// game, and a works-with of the base game in play is not marked not
/// compatible: tak-30bb over Kingdoms, ta-3.1c over Total Annihilation.
void test_base_game_in_play() {
    Scratch scratch;
    Hold hold{scratch.path(), {}};
    install_fact_packages(hold);
    OA_CHECK(fs::is_regular_file(hold.user / "Mutators" / "base-range" / "oamut.yaml"));

    lib::Library library;
    read_for(library, hold, true, {});
    OA_CHECK(library.inputs.base_game == "tak-30bb");
    OA_CHECK(shows(library, "base-range"));
    OA_CHECK(shows(library, "ta-range"));
    lib::set_tab(library, lib::Tab::mutators);
    lib::set_filter(library, lib::Filter::all);
    OA_CHECK(shows(library, "base-range"));
    const lib::Entry* range =
        lib::find_entry(library, lib::EntryId{{}, lib::Kind::mutator, "base-range"});
    OA_CHECK(range != nullptr && range->installed != nullptr && range->installed->mutator);
    if (range != nullptr && range->installed != nullptr && range->installed->mutator) {
        const lib::MutatorFacts& facts = *range->installed->mutator;
        OA_CHECK(facts.works_with.size() == 1 && facts.works_with[0].id == "tak-30bb");
        OA_CHECK(facts.layers == std::vector<std::string>{"units"});
        OA_CHECK(facts.tags == std::vector<std::string>{"gameplay"});
    }
    OA_CHECK(!marked(library, lib::Kind::mutator, "base-range"));
    OA_CHECK(!marked(library, lib::Kind::brain, "base-brain"));
    OA_CHECK(!marked(library, lib::Kind::key_layout, "base-keys"));
    // Total Annihilation's id is another game's here, and no mod is played.
    OA_CHECK(marked(library, lib::Kind::mutator, "ta-range"));
    OA_CHECK(marked(library, lib::Kind::mutator, "ridge-range"));
    OA_CHECK(marked(library, lib::Kind::brain, "ridge-brain"));
    OA_CHECK(marked(library, lib::Kind::key_layout, "ridge-keys"));
    // A brain's card names the base game in play by its game record's name.
    OA_CHECK(lib::base_game_words(library.inputs) == "Kingdoms");
    const lib::Entry* brain =
        lib::find_entry(library, lib::EntryId{{}, lib::Kind::brain, "base-brain"});
    OA_CHECK(brain != nullptr && brain->installed != nullptr && brain->installed->brain);
    if (brain != nullptr && brain->installed != nullptr && brain->installed->brain) {
        const lib::BrainWorksWith works =
            lib::brain_works_with(library.inputs, *brain->installed->brain);
        OA_CHECK(works.fits && works.names == std::vector<std::string>{"Kingdoms"});
    }

    // Over Total Annihilation the same folder reads the other way round.
    read_for(library, hold, false, {});
    OA_CHECK(library.inputs.base_game == "ta-3.1c");
    OA_CHECK(!marked(library, lib::Kind::mutator, "ta-range"));
    OA_CHECK(marked(library, lib::Kind::mutator, "base-range"));
    OA_CHECK(marked(library, lib::Kind::key_layout, "base-keys"));
    OA_CHECK(lib::base_game_words(library.inputs) == "Total Annihilation 3.1c");
}

/// A package made for the played mod is compatible while that mod is
/// played, its works-with shows the installed mod's name, and the player's
/// own key changes are counted on their layout, not listed.
void test_played_mod_fits() {
    Scratch scratch;
    Hold hold{scratch.path(), {}};
    install_fact_packages(hold);
    const fs::path mod = hold.user / "tak-ridge.oamod";
    write_zip(mod, {{"oamod.yaml", bytes_of(mod_text())}});
    install::post_package_file(mod, {});
    // The player's own changes on ridge-keys, in a folder whose name does
    // not say so: the installed-package reader lists it by its manifest's
    // id, and only that id tells it from a layout.
    const fs::path own = hold.user / "Keys" / "ridge-keys-kept";
    fs::create_directories(own);
    {
        std::ofstream out(own / "oakeys.yaml", std::ios::binary);
        out << keys_text("own-ridge-keys", "*");
        OA_CHECK(static_cast<bool>(out));
    }

    lib::Library library;
    read_for(library, hold, true, {"tak-ridge", "1.0", "Tak Ridge"});
    OA_CHECK(library.inputs.played.id == "tak-ridge" && library.inputs.played.version == "1.0");
    OA_CHECK(!marked(library, lib::Kind::mutator, "ridge-range"));
    OA_CHECK(!marked(library, lib::Kind::brain, "ridge-brain"));
    OA_CHECK(!marked(library, lib::Kind::key_layout, "ridge-keys"));
    for (const lib::Kind kind : {lib::Kind::mutator, lib::Kind::brain, lib::Kind::key_layout}) {
        const std::string_view key = kind == lib::Kind::mutator ? "ridge-range"
                                     : kind == lib::Kind::brain ? "ridge-brain"
                                                                : "ridge-keys";
        const lib::Entry* entry =
            lib::find_entry(library, lib::EntryId{{}, kind, std::string(key)});
        OA_CHECK(entry != nullptr && entry->installed != nullptr);
        if (entry == nullptr || entry->installed == nullptr)
            continue;
        const std::vector<lib::WorksWith>* works =
            entry->installed->mutator ? &entry->installed->mutator->works_with
            : entry->installed->brain ? &entry->installed->brain->works_with
            : entry->installed->keys  ? &entry->installed->keys->works_with
                                      : nullptr;
        OA_CHECK(works != nullptr);
        if (works != nullptr) {
            OA_CHECK(works->size() == 1 && (*works)[0].id == "tak-ridge");
            OA_CHECK(works->size() == 1 && (*works)[0].name == "Tak Ridge");
        }
    }
    const lib::Entry* keys =
        lib::find_entry(library, lib::EntryId{{}, lib::Kind::key_layout, "ridge-keys"});
    OA_CHECK(keys != nullptr && keys->installed != nullptr && keys->installed->keys);
    if (keys != nullptr && keys->installed != nullptr && keys->installed->keys) {
        OA_CHECK(keys->installed->keys->own_changes == 1);
        OA_CHECK(keys->installed->keys->changes == 1);
    }
    OA_CHECK(!lib::find_entry(library, lib::EntryId{{}, lib::Kind::key_layout, "own-ridge-keys"}));
    for (const lib::Installed& item : library.inputs.installed)
        OA_CHECK(item.key != "own-ridge-keys");

    // With no mod played, the same packages are made for another mod.
    read_for(library, hold, true, {});
    OA_CHECK(marked(library, lib::Kind::mutator, "ridge-range"));
    OA_CHECK(marked(library, lib::Kind::brain, "ridge-brain"));
    OA_CHECK(marked(library, lib::Kind::key_layout, "ridge-keys"));
}

/// Uninstalling a key layout takes away every choice of it, the shared one
/// and each mod's, and no other. The player's changes on it stay.
void test_uninstalled_layout_is_forgotten() {
    Scratch scratch;
    Hold hold{scratch.path(), {}};
    install_fact_packages(hold);
    const fs::path own = hold.user / "Keys" / "own-ridge-keys";
    fs::create_directories(own);
    std::ofstream(own / "oakeys.yaml", std::ios::binary) << keys_text("own-ridge-keys", "*");

    lib::Library library;
    read_for(library, hold, true, {});
    const std::string shared = "open-annihilation.keys.layout";
    oa::platform::preferences::Values values{
        {shared, "ridge-keys"},
        {shared + ".tak-ridge", "ridge-keys"},
        {shared + ".tak-other", "base-keys"},
        {shared + "s", "ridge-keys"},
    };
    const auto uninstall = [&](const char* key) {
        return content::act_on_library_package(
            hold.user,
            hold.played,
            lib::Action::uninstall,
            library,
            lib::EntryId{{}, lib::Kind::key_layout, key},
            &values
        );
    };
    OA_CHECK(uninstall("ridge-keys").reload);
    OA_CHECK(!fs::exists(hold.user / "Keys" / "ridge-keys"));
    OA_CHECK(fs::exists(own / "oakeys.yaml"));
    const oa::platform::preferences::Values left{
        {shared + ".tak-other", "base-keys"}, {shared + "s", "ridge-keys"}
    };
    OA_CHECK(values == left);
}

/// A folder outside the player's Mods folder is not removed.
void test_outside_folder() {
    Scratch scratch;
    const fs::path player = scratch.path() / "player";
    const fs::path elsewhere = scratch.path() / "elsewhere" / "not-here";
    fs::create_directories(elsewhere);
    const fs::path keep = elsewhere / "keep.txt";
    {
        std::ofstream out(keep);
        out << "keep";
        OA_CHECK(static_cast<bool>(out));
    }
    lib::Inputs inputs;
    play(inputs, true);
    lib::Installed row;
    row.kind = lib::Kind::mod;
    row.key = "outside-mod";
    row.folder = elsewhere;
    row.name = "Outside";
    inputs.installed.push_back(std::move(row));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    const lib::EntryId id{{}, lib::Kind::mod, "outside-mod"};
    OA_CHECK(lib::find_entry(library, id) != nullptr);
    fs::path played;
    const content::LibraryActionResult outside =
        content::act_on_library_package(player, played, lib::Action::uninstall, library, id);
    OA_CHECK(!outside.reload);
    OA_CHECK(
        outside.removal.has_value() && outside.removal->problem == lib::UninstallProblem::outside
    );
    OA_CHECK(text_of(keep) == "keep");
    const install::PackageKind* mods = install::find_kind("oamod");
    OA_CHECK(mods != nullptr);
    if (mods != nullptr) {
        install::ChangeOptions timing{};
        const content::LibraryRemoval removal =
            content::remove_library_package(player, *mods, elsewhere, {}, false, false, timing);
        OA_CHECK(!removal.removed);
        OA_CHECK(removal.problem == lib::UninstallProblem::outside);
        OA_CHECK(removal.detail == "the folder is not in the player's folder");
    }
}

/// The command options a Kingdoms start reads. Every field the start touches is here.
struct NamedStart {
    std::string game{};
    fs::path game_dir{};
    std::vector<std::string> command_words{};
    std::string join_address{};
    bool headless_check{};
    fs::path snapshot{};
    std::string terrain_map{};
    std::optional<std::size_t> match_ticks{};
    std::optional<uint32_t> seed{};
    fs::path trace_digest{};
    bool give_orders{};
    int match_width{};
    int match_height{};
    bool window_resolution{};
    fs::path input_events{};
    std::optional<std::size_t> frame_limit{};
    std::optional<fs::path> preferences_file{};
    std::optional<fs::path> user_folder{};
    std::optional<fs::path> data_dir{};
    std::vector<std::string> mutators{};
    std::vector<std::string> mutator_versions{};
    bool no_mutators{false};
    std::string keys{};
    bool keys_reset{false};
    bool unattended{};
    bool no_game_files_screen{};
    bool check_game_files{};
    enum class Route { folder, demo };
    Route game_files_route{Route::folder};
    fs::path game_files_source{};
    /// --mod-dir, empty when this start did not name one.
    fs::path mod_dir{};
    /// --base-game skips the stored mod for this run.
    bool base_game{};
    /// --mod, empty when this start did not name a profile file.
    fs::path mod_file{};
    /// Library specs for a brain match, empty when this start did not name any.
    std::string brain_match{};
    /// Levels for those seats, empty when this start did not name any.
    std::string brain_levels{};
    /// Sides for those seats, empty when this start did not name any.
    std::string brain_sides{};
    /// Map a brain match plays when --terrain was not given.
    std::string brain_map{};
    fs::path capture_video{};
};

/// The mod folder the last Kingdoms start was given.
fs::path recorded_mod;

/// Records the mod folder a Kingdoms start carries.
///
/// @param facts the start
/// @return 3
int record_start(const oa::app::GameStartFacts& facts) {
    recorded_mod = facts.mod_folder;
    return 3;
}

/// Play now stores the Kingdoms mod folder, and the next Kingdoms start carries it.
/// Switch off clears it. The Total Annihilation key stays absent.
void test_kingdoms_start_folder() {
    Scratch scratch;
    const fs::path mod = scratch.path() / "player" / "Mods" / "tak-ridge";
    fs::create_directories(mod);
    lib::Inputs inputs;
    play(inputs, true);
    lib::Installed row;
    row.kind = lib::Kind::mod;
    row.key = "tak-ridge";
    row.folder = mod;
    row.name = "Tak Ridge";
    inputs.installed.push_back(std::move(row));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    const lib::EntryId id{{}, lib::Kind::mod, "tak-ridge"};
    fs::path played;
    oa::platform::preferences::Values values;
    OA_CHECK(
        content::act_on_library_package(
            scratch.path() / "player", played, lib::Action::play_now, library, id, &values
        )
            .reload
    );
    const fs::path expected = fs::absolute(played).lexically_normal();
    OA_CHECK(played == mod);
    OA_CHECK(values.find(std::string(kModDirectory)) == values.end());
    OA_CHECK(values.contains(std::string(oa::app::kingdoms_mod_directory_preference)));
    const fs::path prefs = scratch.path() / "prefs.conf";
    oa::platform::preferences::save(prefs, values);

    recorded_mod.clear();
    NamedStart options;
    options.game = "kingdoms";
    options.game_dir = scratch.path() / "game";
    options.preferences_file = prefs;
    constexpr std::string_view kingdoms_ids[]{"kingdoms"};
    const oa::app::GameStart starts[]{
        {"kingdoms", kingdoms_ids, record_start, {}, oa::app::game_files::kingdoms_start_hooks}
    };
    const auto choose = [](const NamedStart&, const auto&, auto&) { return false; };
    OA_CHECK(oa::app::game_files::start_named_game(options, starts, {}, {}, choose) == 3);
    OA_CHECK(recorded_mod == expected);

    OA_CHECK(
        content::act_on_library_package(
            scratch.path() / "player", played, lib::Action::switch_off, library, id, &values
        )
            .reload
    );
    OA_CHECK(played.empty());
    OA_CHECK(!values.contains(std::string(oa::app::kingdoms_mod_directory_preference)));
    OA_CHECK(values.find(std::string(kModDirectory)) == values.end());
    oa::platform::preferences::save(prefs, values);
    recorded_mod = "stale";
    OA_CHECK(oa::app::game_files::start_named_game(options, starts, {}, {}, choose) == 3);
    OA_CHECK(recorded_mod.empty());
    OA_CHECK(
        oa::app::chosen_mod_directory({}, false, {}, oa::app::kingdoms_mod_directory_preference)
            .empty()
    );
}

/// A second map does not replace the pack's name, and a head-only call does not either.
void test_map_pack_head_stays() {
    lib::InstalledMaps pack;
    content::append_library_map_pack(
        pack, "First", "key-a", {"kingdoms"}, {"exp"}, "Map", "map", 2, "4x4", "desc", true
    );
    content::append_library_map_pack(
        pack, "Second", "", {"totala"}, {}, "Other", "other", 4, "8x8", "nope", true
    );
    OA_CHECK(pack.name == "First");
    OA_CHECK(pack.key == "key-a");
    OA_CHECK(pack.supported_games.size() == 1);
    if (pack.supported_games.size() == 1)
        OA_CHECK(pack.supported_games[0] == "kingdoms");
    OA_CHECK(pack.maps.size() == 2);
    if (pack.maps.size() == 2) {
        OA_CHECK(pack.maps[0].players == 2);
        OA_CHECK(pack.maps[1].name == "Other");
        OA_CHECK(pack.maps[1].players == 4);
    }

    lib::InstalledMaps head;
    content::append_library_map_pack(
        head, "First", "key-a", {"kingdoms"}, {"exp"}, {}, {}, 0, {}, {}, false
    );
    content::append_library_map_pack(
        head, "Second", "key-b", {"totala"}, {}, "T", "s", 3, "sz", "d", false
    );
    OA_CHECK(head.name == "First");
    OA_CHECK(head.key == "key-a");
    OA_CHECK(head.maps.empty());
    OA_CHECK(head.required_expansions.size() == 1);

    // A pack whose key is empty still keeps the name the first map set.
    lib::InstalledMaps empty_key;
    content::append_library_map_pack(
        empty_key, "First", "", {"kingdoms"}, {"exp"}, "Map", "map", 2, "4x4", "desc", true
    );
    content::append_library_map_pack(
        empty_key, "Second", "key-b", {"totala"}, {}, "Other", "other", 4, "8x8", "nope", true
    );
    OA_CHECK(empty_key.name == "First");
    OA_CHECK(empty_key.key.empty());
    OA_CHECK(empty_key.maps.size() == 2);
}

/// An empty player folder, or an empty package folder, is outside and is not removed.
void test_uninstall_refuses_an_empty_root() {
    Scratch scratch;
    const fs::path mods = scratch.path() / "Mods";
    const fs::path folder = mods / "loose";
    fs::create_directories(folder);
    const install::PackageKind* kind = install::find_kind("oamod");
    OA_CHECK(kind != nullptr);
    if (kind == nullptr)
        return;
    install::ChangeOptions timing{};
    {
        const WorkingDirectory here(scratch.path());
        const content::LibraryRemoval removal =
            content::remove_library_package({}, *kind, folder, {}, false, false, timing);
        OA_CHECK(!removal.removed);
        OA_CHECK(removal.problem == lib::UninstallProblem::outside);
        OA_CHECK(removal.detail == "the folder is not in the player's folder");
    }
    OA_CHECK(fs::is_directory(folder));
    {
        const WorkingDirectory here(mods);
        const content::LibraryRemoval removal =
            content::remove_library_package(scratch.path(), *kind, {}, {}, false, false, timing);
        OA_CHECK(!removal.removed);
        OA_CHECK(removal.problem == lib::UninstallProblem::outside);
        OA_CHECK(removal.detail == "the folder is not in the player's folder");
    }
    OA_CHECK(fs::is_directory(folder));
}

/// The mod folder being played is not removed, even when the row is not marked playing yet.
void test_played_folder_blocks_uninstall() {
    Scratch scratch;
    const fs::path user = scratch.path() / "player";
    const fs::path folder = user / "Mods" / "live-mod";
    fs::create_directories(folder);
    const fs::path keep = folder / "keep.txt";
    {
        std::ofstream out(folder / "oamod.yaml");
        out << mod_text();
        OA_CHECK(static_cast<bool>(out));
        std::ofstream marker(keep);
        marker << "keep";
        OA_CHECK(static_cast<bool>(marker));
    }
    lib::Inputs inputs;
    play(inputs, true);
    lib::Installed row;
    row.kind = lib::Kind::mod;
    row.key = "live-mod";
    row.folder = folder;
    row.name = "Live";
    inputs.installed.push_back(std::move(row));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    const lib::EntryId id{{}, lib::Kind::mod, "live-mod"};
    fs::path played = folder;
    const content::LibraryActionResult blocked =
        content::act_on_library_package(user, played, lib::Action::uninstall, library, id);
    OA_CHECK(!blocked.reload);
    OA_CHECK(
        blocked.removal.has_value() &&
        blocked.removal->blocked == lib::UninstallStep::switch_off_first
    );
    OA_CHECK(text_of(keep) == "keep");
    OA_CHECK(fs::is_directory(folder));
}

/// A language pack that is not in use is removed. A mod's in-use flag does not block it.
void test_idle_language_is_removed() {
    Scratch scratch;
    const fs::path user = scratch.path() / "player";
    const fs::path folder = user / "Languages" / "en-xa";
    fs::create_directories(folder);
    {
        std::ofstream out(folder / "language.yaml");
        out << "oalang: 1\ntag: en-XA\nword: Pseudo\n";
        OA_CHECK(static_cast<bool>(out));
    }
    lib::Inputs inputs;
    play(inputs, true);
    lib::Installed row;
    row.kind = lib::Kind::language;
    row.key = "en-xa";
    row.folder = folder;
    row.name = "Pseudo";
    row.in_use = false;
    inputs.installed.push_back(std::move(row));
    lib::Library library;
    lib::refresh(library, std::move(inputs));
    const lib::EntryId id{{}, lib::Kind::language, "en-xa"};
    fs::path played;
    OA_CHECK(
        content::act_on_library_package(user, played, lib::Action::uninstall, library, id).reload
    );
    OA_CHECK(!fs::exists(folder));
}

/// The commands USE would move are the game's: a layout's key for a command the
/// game does not have is in no list.
void test_moved_commands_are_the_games() {
    Scratch scratch;
    const fs::path keys = scratch.path() / "Keys";
    fs::create_directories(keys / "ridge-keys");
    {
        std::ofstream out(keys / "ridge-keys" / "oakeys.yaml", std::ios::binary);
        out << keys_text("ridge-keys", "*") << "  order.stop: [Ctrl+F11]\n  photo.guides: [U]\n";
        OA_CHECK(static_cast<bool>(out));
    }
    content::KeyReading reading;
    const lib::KeyMoves every =
        content::key_moves_between(keys, "oa-default", "ridge-keys", reading);
    OA_CHECK(every.known && every.clean_total == 2 && every.kept_total == 2);

    reading.action_use = [](void*, std::string_view action, oa::ui::key_bindings::PointerScheme) {
        return action.starts_with("photo.") ? oa::ui::key_bindings::ActionUse::none
                                            : oa::ui::key_bindings::ActionUse::bound;
    };
    const lib::KeyMoves games =
        content::key_moves_between(keys, "oa-default", "ridge-keys", reading);
    OA_CHECK(games.known && games.clean_total == 1 && games.kept_total == 1);
    OA_CHECK(games.clean.size() == 1 && games.clean.front().command == "Stop");
}

/// An empty played path is not the mod's folder, including when that folder is the working directory.
void test_empty_played_is_not_playing() {
    Scratch scratch;
    const fs::path user = scratch.path() / "player";
    const fs::path folder = user / "Mods" / "tak-ridge";
    fs::create_directories(folder);
    {
        std::ofstream out(folder / "oamod.yaml");
        out << mod_text();
        OA_CHECK(static_cast<bool>(out));
    }
    const WorkingDirectory here(folder);
    lib::Inputs inputs;
    play(inputs, true);
    fs::path played;
    const std::string problems = content::fill_library_packages(inputs, user, played, {}, {});
    OA_CHECK(problems.empty());
    bool playing = true;
    bool found = false;
    for (const lib::Installed& row : inputs.installed) {
        if (row.kind != lib::Kind::mod || row.key != kModId)
            continue;
        found = true;
        playing = row.playing;
    }
    OA_CHECK(found);
    OA_CHECK(!playing);
}

/// A missing package file keeps the installer's reason.
void test_unreadable_package_keeps_its_reason() {
    Scratch scratch;
    const fs::path missing = scratch.path() / "missing.oamod";
    install::Origin origin;
    origin.installed = "2000-01-01";
    install::PackageOptions options{};
    install::ChangeOptions timing{};
    const install::PlacedPackage placed = install::install_package_file(
        missing, std::move(origin), scratch.path() / "player", options, timing
    );
    OA_CHECK(!placed.placed);
    OA_CHECK(placed.detail == "the file cannot be opened");
}

/// A Library with one Kingdoms mod of the catalogue, whose files another
/// program holds while the test says so.
struct HeldLibrary {
    Scratch scratch{};
    fs::path user{scratch.path() / "player"};
    fs::path mod{user / "Mods" / kModId};
    fs::path played{};
    install::Origin source{};
    lib::Library library{};
    content::PackageArrivals arrivals{};
    content::PackageRemoval removal{};
    lib::EntryId id{};

    HeldLibrary() {
        source.kind = install::OriginKind::catalogue;
        source.registry = "ridge";
        source.catalogue_id = std::string(kModId);
        id = {source.registry, lib::Kind::mod, std::string(kModId)};
        std::ignore = install::take_package_outcomes();
        fs::create_directories(user);
    }

    /// Hands over the mod as the download queue does.
    void post(std::string_view version) {
        ++source.release;
        const fs::path file = scratch.path() / "ridge.oamod";
        write_zip(file, {{"oamod.yaml", bytes_of(mod_text_at(version))}});
        install::post_package_file(file, source);
    }

    /// Reads the folder, as the Library does, and returns the problems.
    std::string read() {
        lib::Inputs inputs = library.inputs;
        play(inputs, true);
        std::string problems = content::fill_library_packages(
            inputs,
            user,
            played,
            scratch.path(),
            game_facts(true),
            nullptr,
            true,
            nullptr,
            &arrivals
        );
        if (const auto arriving = arrivals.waiting())
            content::keep_changing_row(inputs, library.inputs, arriving->kind, arriving->key);
        lib::refresh(library, std::move(inputs));
        return problems;
    }

    /// The version the Library lists; empty when it lists none.
    [[nodiscard]] std::string listed() const {
        const auto& rows = library.inputs.installed;
        return rows.size() == 1 ? rows.front().version : std::string();
    }

    /// The version in a folder; empty when it holds none that is whole.
    static std::string version_in(const fs::path& folder) {
        const auto held = install::mod_kind().read_installed(folder);
        return held.kind == install::FolderKind::package ? held.version : std::string();
    }

    /// Asks for the uninstall, which `removal` makes.
    content::LibraryActionResult uninstall() {
        for (const lib::Entry& entry : library.entries)
            if (entry.id.key == kModId)
                return content::act_on_library_package(
                    user, played, lib::Action::uninstall, library, entry.id, nullptr, &removal
                );
        return {};
    }

    /// Checks that Mods holds the mod and nothing an install left.
    void expect_settled() const {
        for (const auto& entry : fs::directory_iterator(mod.parent_path())) {
            const std::string name = entry.path().filename().string();
            OA_CHECK(name == kModId || name == ".oamod-lock");
        }
    }
};

/// Each change ends well when the files are held for two seconds, and the
/// caller goes on meanwhile, its row in the list.
void test_files_held_for_a_while() {
    HeldLibrary run;
    std::string old;
    // An install, then two updates, each keeping the version before it.
    for (const std::string version : {"1.0", "2.0", "3.0"}) {
        oa::test::HeldFiles held(2000);
        held.pause();
        run.arrivals.timing = held.timing();
        run.post(version);
        OA_CHECK(run.read().empty() && run.arrivals.busy() && !run.arrivals.ended());
        OA_CHECK(run.arrivals.waiting() == run.id);
        OA_CHECK(run.listed() == old);
        // Reading again, as each frame may, leaves it be.
        OA_CHECK(run.read().empty() && run.arrivals.busy() && run.listed() == old);
        OA_CHECK(install::take_package_outcomes().empty());
        held.resume();
        oa::test::wait_for_end([&] { return run.arrivals.ended(); });
        OA_CHECK(run.read().empty() && !run.arrivals.busy() && run.listed() == version);
        OA_CHECK(held.waited() >= 2000);
        const auto told = install::take_package_outcomes();
        OA_CHECK(told.size() == 1 && told.front().result == install::OutcomeResult::installed);
        OA_CHECK(HeldLibrary::version_in(run.mod / ".backup") == old);
        run.expect_settled();
        old = version;
    }
    // A roll back.
    {
        oa::test::HeldFiles held(2000);
        held.pause();
        install::ChangeWorker worker(held.timing());
        bool told = false;
        std::optional<kit::Question> failure;
        content::roll_back_library_package(
            worker,
            run.user,
            run.scratch.path(),
            run.library.inputs,
            run.library.inputs.installed.front(),
            run.library.text,
            [&](std::optional<kit::Question> notice) {
                told = true;
                failure = std::move(notice);
            }
        );
        OA_CHECK(worker.busy() && !told);
        held.resume();
        oa::test::wait_for_end([&] { return worker.ended(); });
        OA_CHECK(worker.pump() && told && !failure);
        OA_CHECK(run.read().empty() && run.listed() == "2.0");
        OA_CHECK(HeldLibrary::version_in(run.mod / ".backup") == "3.0");
        run.expect_settled();
    }
    // An uninstall.
    oa::test::HeldFiles held(2000);
    held.pause();
    run.removal.worker.timing = held.timing();
    OA_CHECK(run.uninstall().waiting);
    OA_CHECK(content::end_library_removal(run.removal, run.played, nullptr).waiting);
    // A second press meanwhile is refused, and disturbs nothing.
    const auto second = run.uninstall();
    OA_CHECK(
        !second.waiting && second.removal && second.removal->problem == lib::UninstallProblem::busy
    );
    held.resume();
    oa::test::wait_for_end([&] { return run.removal.worker.ended(); });
    const auto done = content::end_library_removal(run.removal, run.played, nullptr);
    OA_CHECK(!done.waiting && done.reload && !fs::exists(run.mod));
    OA_CHECK(run.read().empty() && run.library.inputs.installed.empty());
    run.expect_settled();
}

/// Files held for longer than a change waits: the message tells of it, the
/// version there stays whole, and the same press works once they are free.
void test_files_held_too_long() {
    HeldLibrary run;
    run.post("1.0");
    OA_CHECK(run.read().empty() && run.listed() == "1.0");
    run.post("2.0");
    OA_CHECK(run.read().empty() && run.listed() == "2.0");
    std::ignore = install::take_package_outcomes();
    const auto whole = [&] {
        OA_CHECK(HeldLibrary::version_in(run.mod) == "2.0");
        OA_CHECK(HeldLibrary::version_in(run.mod / ".backup") == "1.0");
    };
    oa::test::HeldFiles held(oa::test::HeldFiles::for_good);
    // A roll back.
    install::ChangeWorker worker(held.timing());
    std::optional<kit::Question> failure;
    const auto roll_back = [&] {
        failure.reset();
        content::roll_back_library_package(
            worker,
            run.user,
            run.scratch.path(),
            run.library.inputs,
            run.library.inputs.installed.front(),
            run.library.text,
            [&](std::optional<kit::Question> notice) { failure = std::move(notice); }
        );
        oa::test::wait_for_end([&] { return !worker.busy() || worker.ended(); });
        std::ignore = worker.pump();
    };
    roll_back();
    OA_CHECK(failure.has_value());
    whole();
    // An uninstall.
    run.removal.worker.timing = held.timing();
    const auto uninstall = [&] {
        auto done = run.uninstall();
        if (!done.waiting)
            return done;
        oa::test::wait_for_end([&] { return run.removal.worker.ended(); });
        return content::end_library_removal(run.removal, run.played, nullptr);
    };
    const auto refused = uninstall();
    OA_CHECK(
        !refused.reload && refused.removal &&
        refused.removal->problem == lib::UninstallProblem::not_moved
    );
    whole();
    // An update.
    run.arrivals.timing = held.timing();
    run.post("3.0");
    std::string problems = run.read();
    oa::test::wait_for_end([&] { return !run.arrivals.busy() || run.arrivals.ended(); });
    problems += run.read();
    OA_CHECK(!problems.empty() && held.waited() >= 10'000 && run.listed() == "2.0");
    whole();
    const auto told = install::take_package_outcomes();
    OA_CHECK(
        told.size() == 1 && told.front().result == install::OutcomeResult::refused &&
        !told.front().reason.empty()
    );
    // Once the files are free, each press does its work.
    held.let_go();
    roll_back();
    OA_CHECK(!failure && run.read().empty() && run.listed() == "1.0");
    run.post("3.0");
    OA_CHECK(run.read().empty() && run.listed() == "3.0");
    OA_CHECK(uninstall().reload && !fs::exists(run.mod));
}

/// The game closes while an update waits, before or halfway through it. The
/// package goes back to the inbox, the next start's recovery leaves a whole
/// version in the folder, and the update is installed then.
void test_closing_while_files_are_held() {
    for (int renames = 0; renames < 2; ++renames) {
        const Scratch kept;
        const fs::path user = kept.path() / "player";
        const fs::path mod = user / "Mods" / kModId;
        const fs::path file = kept.path() / "ridge.oamod";
        install::Origin source;
        source.kind = install::OriginKind::catalogue;
        source.registry = "ridge";
        source.catalogue_id = std::string(kModId);
        oa::test::HeldFiles held(oa::test::HeldFiles::for_good, renames);
        const auto read = [&](std::string_view version, content::PackageArrivals& arrivals) {
            if (!version.empty()) {
                ++source.release;
                write_zip(file, {{"oamod.yaml", bytes_of(mod_text_at(version))}});
                install::post_package_file(file, source);
            }
            lib::Inputs inputs;
            play(inputs, true);
            OA_CHECK(
                content::fill_library_packages(
                    inputs,
                    user,
                    {},
                    kept.path(),
                    game_facts(true),
                    nullptr,
                    true,
                    nullptr,
                    &arrivals
                )
                    .empty()
            );
        };
        {
            content::PackageArrivals arrivals;
            read("1.0", arrivals);
            arrivals.timing = held.timing();
            // The usual wait sleeps, and closing ends it.
            arrivals.timing.hooks.wait = nullptr;
            read("2.0", arrivals);
            OA_CHECK(arrivals.busy() && !arrivals.ended());
        }
        OA_CHECK(install::package_files_waiting());
        const auto recovery = install::recover_changes(install::mod_kind(), user / "Mods");
        install::Discarder discarder;
        discarder.add(recovery.discards);
        while (discarder.step()) {
        }
        const std::string whole = HeldLibrary::version_in(mod);
        OA_CHECK(whole == "1.0" || whole == "2.0");
        content::PackageArrivals next;
        read({}, next);
        OA_CHECK(!install::package_files_waiting() && !next.busy());
        OA_CHECK(HeldLibrary::version_in(mod) == "2.0");
    }
}

} // namespace

int main() {
    try {
        test_packages();
        test_installed_shader();
        test_catalogue_mod();
        test_graphics_releases();
        test_download_outcomes();
        test_base_game_in_play();
        test_played_mod_fits();
        test_uninstalled_layout_is_forgotten();
        test_outside_folder();
        test_kingdoms_start_folder();
        test_map_pack_head_stays();
        test_uninstall_refuses_an_empty_root();
        test_played_folder_blocks_uninstall();
        test_idle_language_is_removed();
        test_moved_commands_are_the_games();
        test_empty_played_is_not_playing();
        test_unreadable_package_keeps_its_reason();
        test_files_held_for_a_while();
        test_files_held_too_long();
        test_closing_while_files_are_held();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "exception: %s\n", error.what());
        ++oa::test::failed_checks();
    }
    return oa::test::check_exit_status();
}
