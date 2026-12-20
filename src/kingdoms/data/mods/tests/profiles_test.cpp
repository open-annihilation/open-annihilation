// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A profile the player placed is listed, and Settings stores its folder.
// An archive name is part of the sim hash. A profile that changes no
// simulation data keeps 4.0BB's sim hash, and its text says why.

#include "oa/kingdoms/data/mods/archive_mount.hpp"
#include "oa/kingdoms/data/mods.hpp"

#include "oa/app/mod_profile.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/settings/settings.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace mods = oa::kingdoms::data::mods;
namespace profiles = oa::data::mod_profile;
namespace settings = oa::ui::settings;
namespace prefs = oa::platform::preferences;
namespace fs = std::filesystem;

profiles::ResolveOptions kingdoms_options() {
    profiles::ResolveOptions options;
    options.game = profiles::kingdoms_base_game_id;
    return options;
}

void write_text(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
}

std::string read_text(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string profile_text(
    std::string_view id,
    std::string_view name,
    std::string_view description,
    std::string_view layout
) {
    std::string text;
    text += "oamod: 1\n";
    text += "id: ";
    text += id;
    text += "\nname: ";
    text += name;
    text += "\nversion: \"1\"\n";
    text += "description: ";
    text += description;
    text += "\nrequires: {base: tak-30bb, catalogue: 1}\n";
    text += "supportedGames: [kingdoms]\n";
    text += "author: {name: Test}\n";
    text += "packaging: {revision: 1, date: 2026-10-10, packager: Open Annihilation}\n";
    text += layout;
    return text;
}

profiles::ResolveResult resolve(std::string_view text) {
    const auto bytes =
        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size());
    const profiles::ResolveResult result =
        profiles::resolve_profile(bytes, "oamod.yaml", kingdoms_options());
    if (!result.resolution) {
        for (const auto& error : result.errors)
            std::cerr << error.path << ": " << error.message << '\n';
    }
    return result;
}

std::string absolute_folder(const fs::path& folder) {
    return oa::platform::path_to_utf8(fs::absolute(folder).lexically_normal());
}

void archive_name_changes_the_sim_hash() {
    const std::string base = profiles::base_game_profile_text(profiles::kingdoms_base_game_id);
    const profiles::ResolveResult plain = resolve(base);
    OA_CHECK(plain.resolution.has_value());
    const std::string pictures = profile_text(
        "picture-only",
        "Pictures",
        "Pictures only. No simulation data, so the sim hash stays 4.0BB.",
        ""
    );
    const std::string units = profile_text(
        "unit-data",
        "Unit data",
        "One unit file inside an archive.",
        "layout:\n  installation-archives: [\"unit data.hpi\"]\n"
    );
    const std::string other = profile_text(
        "unit-data",
        "Unit data",
        "One unit file inside an archive.",
        "layout:\n  installation-archives: [\"other-data.hpi\"]\n"
    );
    const profiles::ResolveResult picture = resolve(pictures);
    const profiles::ResolveResult unit = resolve(units);
    const profiles::ResolveResult second = resolve(other);
    OA_CHECK(picture.resolution.has_value());
    OA_CHECK(unit.resolution.has_value());
    OA_CHECK(second.resolution.has_value());
    if (!plain.resolution || !picture.resolution || !unit.resolution || !second.resolution)
        return;
    OA_CHECK(picture.resolution->profile.sim_hash == plain.resolution->profile.sim_hash);
    OA_CHECK(unit.resolution->profile.sim_hash != plain.resolution->profile.sim_hash);
    OA_CHECK(unit.resolution->profile.sim_hash != second.resolution->profile.sim_hash);
    // The sim hash is the name a room compares. The start reads this list.
    OA_CHECK(unit.resolution->profile.layout.installation_archives.size() == 1);
    OA_CHECK(
        !unit.resolution->profile.layout.installation_archives.empty() &&
        unit.resolution->profile.layout.installation_archives[0] == "unit data.hpi"
    );
    OA_CHECK(picture.resolution->profile.layout.installation_archives.empty());
    OA_CHECK(
        unit.resolution->canonical.find("\"installation-archives\":[\"unit data.hpi\"]") !=
        std::string::npos
    );
    OA_CHECK(
        second.resolution->canonical.find("\"installation-archives\":[\"other-data.hpi\"]") !=
        std::string::npos
    );
    OA_CHECK(picture.resolution->canonical.find("installation-archives") == std::string::npos);
    OA_CHECK(
        picture.resolution->profile.description.find("sim hash stays 4.0BB") != std::string::npos
    );
}

void settings_stores_the_folder() {
    const auto root = oa::test::make_scratch_directory("kingdoms-mod-rows");
    const auto mods_folder = root / "Mods";
    const auto picture = mods_folder / "a-picture";
    const auto unit = mods_folder / "b-unit";
    const auto broken = mods_folder / "broken";
    const auto hidden = mods_folder / ".secret";
    const std::string picture_text = profile_text(
        "picture-only",
        "Pictures",
        "Pictures only. No simulation data, so the sim hash stays 4.0BB.",
        ""
    );
    const std::string unit_text = profile_text(
        "unit-data",
        "Unit data",
        "One unit file inside an archive.",
        "layout:\n  installation-archives: [\"unit data.hpi\"]\n"
    );
    write_text(picture / "oamod.yaml", picture_text);
    write_text(unit / "oamod.yaml", unit_text);
    write_text(broken / "oamod.yaml", "oamod: 1\n  id: broken\n");
    write_text(
        hidden / "oamod.yaml", profile_text("secret-pack", "Secret", "A hidden folder.", "")
    );
    const std::string picture_before = read_text(picture / "oamod.yaml");
    const std::string unit_before = read_text(unit / "oamod.yaml");
    const auto placed = oa::app::list_mods_in(mods_folder);
    const mods::InstalledMods installed = mods::publish_installed(placed);
    OA_CHECK(installed.ids.size() == 3);
    OA_CHECK(installed.ids.size() == installed.folders.size());
    if (installed.ids.size() != 3)
        return;
    OA_CHECK(installed.ids[0] == mods::none_id);
    OA_CHECK(installed.names[0] == "No Mod");
    OA_CHECK(installed.folders[0].empty());
    OA_CHECK(installed.ids[1] == "picture-only");
    OA_CHECK(installed.ids[2] == "unit-data");
    OA_CHECK(installed.folders[2] == absolute_folder(unit));
    bool saw_secret = false;
    bool saw_broken = false;
    for (const std::string_view id : installed.ids) {
        if (id == "secret-pack")
            saw_secret = true;
        if (id == "broken")
            saw_broken = true;
    }
    OA_CHECK(!saw_secret);
    OA_CHECK(!saw_broken);

    settings::set_kingdoms_mod_choices(
        {installed.ids, installed.names, installed.details, installed.folders}
    );
    const auto preferences = root / "preferences.conf";
    prefs::save(preferences, {{"untouched", "kept"}, {"kingdoms.mods.row", "stale"}});
    settings::SwitchHooks hooks;
    hooks.request.profile = &preferences;
    hooks.request.playing = settings::GameShown::kingdoms;
    settings::set_switch_hooks(hooks);
    settings::Overlay overlay;
    overlay.open_menu("mainmenu1");
    OA_CHECK(overlay.open_settings());
    const auto control = [&](std::string_view name) {
        for (const auto& one : overlay.controls().controls)
            if (one.name == name)
                return one;
        OA_CHECK(false);
        return oa::ui::kit::Control{};
    };
    const auto press = [&](std::string_view name) {
        const auto one = control(name);
        if (one.rect.width <= 0)
            return;
        const int x = 80 + one.rect.x + one.rect.width / 2;
        const int y = 78 + one.rect.y + one.rect.height / 2;
        (void)overlay.touch(x, y);
        (void)overlay.release(x, y);
    };
    const auto shows = [&](std::string_view sentence) {
        for (const auto& item : overlay.controls().items)
            if (item.text == sentence)
                return true;
        return false;
    };
    press("settings.nav.mods");
    OA_CHECK(control("settings.mods.profile").text == "No Mod");
    OA_CHECK(shows(installed.details[0]));
    press("settings.mods.profile");
    OA_CHECK(control("settings.mods.profile").text == "Pictures");
    OA_CHECK(shows(installed.details[1]));
    press("settings.mods.profile");
    OA_CHECK(control("settings.mods.profile").text == "Unit data");
    press("settings.mods.open");
    OA_CHECK(overlay.take_folder_request());
    OA_CHECK(overlay.folder_name() == "Mods");
    press("settings.ok");
    const auto saved = prefs::load(preferences);
    OA_CHECK(saved.contains("untouched") && saved.at("untouched") == "kept");
    OA_CHECK(!saved.contains("kingdoms.mods.row"));
    OA_CHECK(saved.contains(std::string(mods::folder_preference)));
    OA_CHECK(saved.at(std::string(mods::folder_preference)) == absolute_folder(unit));
    OA_CHECK(read_text(picture / "oamod.yaml") == picture_before);
    OA_CHECK(read_text(unit / "oamod.yaml") == unit_before);

    prefs::save(preferences, {{std::string(mods::folder_preference), absolute_folder(unit)}});
    OA_CHECK(overlay.open_settings());
    press("settings.nav.mods");
    OA_CHECK(control("settings.mods.profile").text == "Unit data");
    OA_CHECK(shows(installed.details[2]));
    press("settings.mods.profile");
    OA_CHECK(control("settings.mods.profile").text == "No Mod");
    press("settings.ok");
    const auto cleared = prefs::load(preferences);
    OA_CHECK(!cleared.contains(std::string(mods::folder_preference)));
    settings::set_switch_hooks({});
    settings::set_kingdoms_mod_choices({});
}

bool listed(const mods::InstalledMods& installed, std::string_view id) {
    for (const std::string_view one : installed.ids)
        if (one == id)
            return true;
    return false;
}

void placed_rows_follow_the_profile() {
    const auto root = oa::test::make_scratch_directory("kingdoms-mod-placed");
    const auto mods_folder = root / "Mods";
    const auto write_id = [&](const fs::path& folder, std::string_view id, std::string_view file) {
        write_text(folder / file, profile_text(id, "Pack", "A placed profile.", ""));
    };
    write_id(mods_folder / "a0", "a0", "oamod.yaml");
    write_id(mods_folder / "a1", "a1", "oamod.yaml");
    write_id(mods_folder / "a9", "a9", "oamod.yaml");
    write_id(mods_folder / "zed", "z9", "oamod.yaml");
    write_id(mods_folder / "hyphen", "a-b", "oamod.yaml");
    write_id(mods_folder / "reserved", "none", "oamod.yaml");
    write_id(mods_folder / "caps", "caps-pack", "OAMOD.YAML");
    write_id(mods_folder / "mixed", "mixed-pack", "OaMod.YaMl");
    std::string huge = profile_text("too-big", "Huge", "One byte past the limit.", "");
    huge.append(oa::formats::oamod::max_input_bytes - huge.size(), '\n');
    huge.push_back('x');
    write_text(mods_folder / "huge" / "oamod.yaml", huge);

    const mods::InstalledMods installed =
        mods::publish_installed(oa::app::list_mods_in(mods_folder));
    OA_CHECK(listed(installed, "a0"));
    OA_CHECK(listed(installed, "a1"));
    OA_CHECK(listed(installed, "a9"));
    OA_CHECK(listed(installed, "z9"));
    OA_CHECK(listed(installed, "a-b"));
    OA_CHECK(listed(installed, "caps-pack"));
    OA_CHECK(listed(installed, "mixed-pack"));
    OA_CHECK(!listed(installed, "none") || installed.ids[0] == mods::none_id);
    OA_CHECK(installed.ids[0] == mods::none_id);
    int none_rows = 0;
    for (const std::string_view id : installed.ids)
        if (id == mods::none_id)
            ++none_rows;
    OA_CHECK(none_rows == 1);
    OA_CHECK(!listed(installed, "too-big"));

    const auto only = root / "Only";
    write_id(only / "a1", "a1", "oamod.yaml");
    const mods::InstalledMods again = mods::publish_installed(oa::app::list_mods_in(only));
    OA_CHECK(again.ids.size() == 2);
    OA_CHECK(again.ids[0] == mods::none_id);
    OA_CHECK(again.ids[1] == "a1");
    OA_CHECK(!listed(again, "a0"));
    OA_CHECK(!listed(again, "z9"));
}

void press_control(settings::Overlay& overlay, std::string_view name) {
    for (const auto& one : overlay.controls().controls) {
        if (one.name != name || one.rect.width <= 0)
            continue;
        const int x = 80 + one.rect.x + one.rect.width / 2;
        const int y = 78 + one.rect.y + one.rect.height / 2;
        (void)overlay.touch(x, y);
        (void)overlay.release(x, y);
        return;
    }
}

void open_mods_page(const fs::path& preferences, settings::Overlay& overlay) {
    settings::SwitchHooks hooks;
    hooks.request.profile = &preferences;
    hooks.request.playing = settings::GameShown::kingdoms;
    settings::set_switch_hooks(hooks);
    overlay.open_menu("mainmenu1");
    OA_CHECK(overlay.open_settings());
    press_control(overlay, "settings.nav.mods");
}

void the_first_saved_row_is_shown() {
    const auto root = oa::test::make_scratch_directory("kingdoms-mod-first");
    const std::string picture_id = "picture-only";
    const std::string unit_id = "unit-data";
    const std::string picture_name = "Pictures";
    const std::string unit_name = "Unit data";
    const std::string picture_detail = "A picture pack.";
    const std::string unit_detail = "A unit pack.";
    const std::string picture_folder = absolute_folder(root / "picture");
    const std::string unit_folder = absolute_folder(root / "unit");
    const std::string_view ids[] = {picture_id, unit_id};
    const std::string_view names[] = {picture_name, unit_name};
    const std::string_view details[] = {picture_detail, unit_detail};
    const std::string_view folders[] = {picture_folder, unit_folder};
    settings::set_kingdoms_mod_choices(
        {std::span<const std::string_view>(ids, 2),
         std::span<const std::string_view>(names, 2),
         std::span<const std::string_view>(details, 2),
         std::span<const std::string_view>(folders, 2)}
    );
    const auto preferences = root / "preferences.conf";
    prefs::save(preferences, {{std::string(mods::folder_preference), picture_folder}});
    settings::Overlay overlay;
    open_mods_page(preferences, overlay);
    bool saw_detail = false;
    for (const auto& item : overlay.controls().items)
        if (item.text == picture_detail)
            saw_detail = true;
    OA_CHECK(saw_detail);

    // A press moves to the next row, and the last row wraps to the first.
    prefs::save(preferences, {{std::string(mods::folder_preference), unit_folder}});
    open_mods_page(preferences, overlay);
    press_control(overlay, "settings.mods.profile");
    press_control(overlay, "settings.ok");
    const auto saved = prefs::load(preferences);
    OA_CHECK(saved.contains(std::string(mods::folder_preference)));
    if (saved.contains(std::string(mods::folder_preference)))
        OA_CHECK(saved.at(std::string(mods::folder_preference)) == picture_folder);
    settings::set_switch_hooks({});
    settings::set_kingdoms_mod_choices({});
}

void put32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
    bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
    bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
}

/// One stored HPI version 2 archive: one directory, one file, the trailer.
std::vector<uint8_t>
stored_v2(std::string_view directory, std::string_view file, std::string_view payload) {
    std::vector<uint8_t> names;
    const auto add_name = [&](std::string_view text) {
        const auto at = static_cast<uint32_t>(names.size());
        names.insert(names.end(), text.begin(), text.end());
        names.push_back(0);
        return at;
    };
    const auto root_name = add_name("");
    const auto directory_name = add_name(directory);
    const auto file_name = add_name(file);
    std::vector<uint8_t> directory_bytes(64);
    put32(directory_bytes, 0, root_name);
    put32(directory_bytes, 4, 20);
    put32(directory_bytes, 8, 1);
    put32(directory_bytes, 20, directory_name);
    put32(directory_bytes, 32, 40);
    put32(directory_bytes, 36, 1);
    put32(directory_bytes, 40, file_name);
    put32(directory_bytes, 44, 32);
    put32(directory_bytes, 48, static_cast<uint32_t>(payload.size()));
    put32(directory_bytes, 56, 1);
    const auto directory_offset = static_cast<uint32_t>(32 + payload.size());
    const auto name_offset = directory_offset + static_cast<uint32_t>(directory_bytes.size());
    std::vector<uint8_t> header(32);
    put32(header, 0, 0x49504148U);
    put32(header, 4, 0x00020000U);
    put32(header, 8, directory_offset);
    put32(header, 12, static_cast<uint32_t>(directory_bytes.size()));
    put32(header, 16, name_offset);
    put32(header, 20, static_cast<uint32_t>(names.size()));
    put32(header, 24, 32);
    std::vector<uint8_t> out;
    out.insert(out.end(), header.begin(), header.end());
    out.insert(out.end(), payload.begin(), payload.end());
    out.insert(out.end(), directory_bytes.begin(), directory_bytes.end());
    out.insert(out.end(), names.begin(), names.end());
    out.insert(out.end(), oa::formats::hpi::Trailer.begin(), oa::formats::hpi::Trailer.end());
    return out;
}

void write_bytes(const fs::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary);
    output.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

oa::DiscoveredArchive failed_archive(const fs::path& path, std::string error, bool left_out) {
    oa::DiscoveredArchive archive;
    archive.path = path;
    archive.error = std::move(error);
    archive.left_out = left_out;
    return archive;
}

/// A named archive that is not there stops the mount. One that is there is
/// read. The demo name is left out of the groups. A version the scan refuses
/// is named in the refusal.
void a_named_archive_is_mounted_or_refused() {
    profiles::ModProfile unit;
    unit.layout.installation_archives = {"unit data.hpi"};
    const fs::path file = "mods/unit/oamod.yaml";
    const auto missing = failed_archive(
        "mods/unit/unit data.hpi", "installation archive 'unit data.hpi' is missing", false
    );
    const auto text = mods::installation_archive_refusal(&unit, file, std::span{&missing, 1});
    OA_CHECK(text.find("installation archive 'unit data.hpi' is missing") != std::string::npos);
    OA_CHECK(text.find("mods/unit/oamod.yaml") != std::string::npos);
    OA_CHECK(text.find("layout.installation-archives") != std::string::npos);

    profiles::ModProfile two;
    two.layout.installation_archives = {"other.hpi", "unit data.hpi"};
    OA_CHECK(
        mods::installation_archive_refusal(&two, file, std::span{&missing, 1})
            .find("unit data.hpi") != std::string::npos
    );
    const auto left_out = failed_archive(missing.path, missing.error, true);
    OA_CHECK(mods::installation_archive_refusal(&unit, file, std::span{&left_out, 1}).empty());
    oa::DiscoveredArchive mounted = missing;
    mounted.mounted = true;
    OA_CHECK(mods::installation_archive_refusal(&unit, file, std::span{&mounted, 1}).empty());
    oa::DiscoveredArchive already = missing;
    already.already_mounted = true;
    OA_CHECK(mods::installation_archive_refusal(&unit, file, std::span{&already, 1}).empty());
    oa::DiscoveredArchive hiding = missing;
    hiding.hiding = true;
    OA_CHECK(mods::installation_archive_refusal(&unit, file, std::span{&hiding, 1}).empty());
    OA_CHECK(mods::installation_archive_refusal(nullptr, file, std::span{&missing, 1}).empty());

    const auto root = oa::test::make_scratch_directory("kingdoms-mod-archives");
    const auto game = root / "game";
    const auto disc = root / "disc";
    fs::create_directories(game);
    fs::create_directories(disc);
    write_bytes(game / "data.hpi", stored_v2("notes", "from-data.txt", "data"));
    write_bytes(game / "demo.hpi", stored_v2("notes", "from-demo.txt", "demo"));
    const oa::HpiWriteFile old_file{"notes/from-old.txt", {'x'}, oa::formats::hpi::CompressionNone};
    write_bytes(game / "old.hpi", oa::write_hpi(std::span{&old_file, 1}));
    write_bytes(disc / "unit data.hpi", stored_v2("notes", "from-unit.txt", "unit"));

    oa::AssetStore store(game);
    auto plan = oa::kingdoms_discovery_plan();
    std::size_t mounted_count = 0;
    std::string refused;
    mods::KingdomsArchiveMount mount{
        .demo = false,
        .demo_archive = "demo.hpi",
        .profile = &unit,
        .profile_file = file,
        .store = &store,
        .archives_mounted = &mounted_count,
        .removable = std::span{&disc, 1},
        .reject = [](void* context,
                     const std::string& problem) { *static_cast<std::string*>(context) = problem; },
        .reject_context = &refused,
    };
    OA_CHECK(mods::take_kingdoms_archives(plan, mount));
    OA_CHECK(refused.empty());
    OA_CHECK(mounted_count == 2);
    const auto from_data = store.read_if_present("notes/from-data.txt");
    const auto from_unit = store.read_if_present("notes/from-unit.txt");
    OA_CHECK(from_data && from_data->bytes == std::vector<uint8_t>({'d', 'a', 't', 'a'}));
    OA_CHECK(from_unit && from_unit->bytes == std::vector<uint8_t>({'u', 'n', 'i', 't'}));
    OA_CHECK(!store.read_if_present("notes/from-demo.txt"));

    oa::AssetStore again(game);
    auto old_plan = oa::kingdoms_discovery_plan();
    profiles::ModProfile old_profile;
    old_profile.layout.installation_archives = {"old.hpi"};
    std::size_t old_count = 0;
    mods::KingdomsArchiveMount old_mount{
        .demo = false,
        .demo_archive = "demo.hpi",
        .profile = &old_profile,
        .profile_file = file,
        .store = &again,
        .archives_mounted = &old_count,
        .reject = [](void* context,
                     const std::string& problem) { *static_cast<std::string*>(context) = problem; },
        .reject_context = &refused,
    };
    refused.clear();
    OA_CHECK(!mods::take_kingdoms_archives(old_plan, old_mount));
    OA_CHECK(refused.find("unsupported HPI version") != std::string::npos);
    OA_CHECK(!again.read_if_present("notes/from-old.txt"));

    oa::AssetStore absent(game);
    auto absent_plan = oa::kingdoms_discovery_plan();
    std::size_t absent_count = 0;
    mods::KingdomsArchiveMount absent_mount = mount;
    absent_mount.store = &absent;
    absent_mount.archives_mounted = &absent_count;
    absent_mount.removable = {};
    refused.clear();
    OA_CHECK(!mods::take_kingdoms_archives(absent_plan, absent_mount));
    OA_CHECK(refused.find("installation archive 'unit data.hpi' is missing") != std::string::npos);
}

} // namespace

int main() {
    archive_name_changes_the_sim_hash();
    placed_rows_follow_the_profile();
    settings_stores_the_folder();
    the_first_saved_row_is_shown();
    a_named_archive_is_mounted_or_refused();
    return oa::test::check_exit_status();
}
