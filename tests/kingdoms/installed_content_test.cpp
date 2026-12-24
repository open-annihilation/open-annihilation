// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Read the Kingdoms installation, including hidden copies of archive entries.
// The companion checks read related files together in game search order.
#include "oa/audio/wave_chunks.hpp"
#include "oa/formats/cob.hpp"
#include "oa/formats/crt.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/formats/png.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/formats/zip.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;
using namespace oa::formats;
using Bytes = std::span<const uint8_t>;

/// Folds a game path to the spelling used by the inventory.
std::string fold(std::string name) {
    for (char& c : name) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        else if (c == '\\')
            c = '/';
    }
    return name;
}

/// Reads every row and the end chunk.
bool picture(Bytes bytes) {
    png::Info info{};
    if (!png::read_info(bytes, {}, &info))
        return false;
    const auto stride = png::row_bytes(info.header, {});
    if (!stride || info.header.height > (256U << 20) / stride)
        return false;
    std::vector<uint8_t> rows(stride * info.header.height);
    return png::read_image(bytes, info, {}, {}, rows) == png::Progress::end;
}

/// Checks the packaged files, including their checksums.
bool package(Bytes bytes) {
    zip::CentralDirectory directory;
    zip::ZipError error{};
    if (!zip::read_directory(bytes, directory, error) || directory.entries.empty())
        return false;
    std::vector<uint8_t> data;
    for (const auto& entry : directory.entries)
        if (!entry.directory && !zip::read_entry(bytes, entry, data, error))
            return false;
    return true;
}

/// Lists the files with no stand-alone game reader and the reason for each.
const char* exception(const std::string& name) {
    if (name == "ipuninst.isu" || name == "unins000.exe" || name == "unins000.dat" ||
        name == "unins000.ini")
        return "uninstaller";
    if (name == ".ds_store" || name.ends_with("/.ds_store"))
        return "Finder folder settings";
    if (name == "anims/zonlogo.gaf")
        return "empty animation";
    if (name == "anims/spl2gaf.bat" || name == "palettes/makeshades.bat")
        return "artwork batch file";
    if (name == "gamedata/soundclasses/vssver.scc" || name == "guis/vssver.scc")
        return "source control metadata";
    if (name == "gog-mod.hpi")
        return "archive signature rejected during discovery";
    if (name == "guis/byhouse0.gui")
        return "screen ends inside a token at byte 118";
    return nullptr;
}

/// Checks the data in a single file. Table sets and movies also run through
/// the palette and movie readers as groups in the same test.
bool accepts(const std::string& name, const std::string& ext, Bytes bytes) {
    if (name == "anims/zonlogo.gaf")
        return bytes.empty() &&
               !gaf::parse(bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms).ok();
    if (bytes.empty())
        return false;
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (ext == ".3do")
        return objects3d::load_3do(std::as_bytes(bytes)).ok();
    if (ext == ".tnt" || ext == ".bad" || ext == ".old")
        return tnt::parse(bytes, tnt::Accepted::kingdoms).ok();
    if (ext == ".ota")
        return ota::parse(text).ok();
    if (ext == ".crt")
        return crt::parse(bytes).ok();
    if (ext == ".tdf" || ext == ".fbi")
        return tdf::OwnedDocument{}.parse(text);
    if (ext == ".gui") {
        const auto screen = gui::parse(text);
        if (name == "guis/byhouse0.gui")
            return !screen.ok() && screen.error.offset == 118 &&
                   screen.error.detail == static_cast<uint16_t>(gui::Fault::mid_token);
        return screen.ok();
    }
    if (ext == ".tsf")
        return tsf::parse(text).ok();
    if (ext == ".cob") {
        cob::ParseLimits limits{};
        limits.rules = cob::Rules::kingdoms;
        return cob::parse_cob(bytes, limits).ok();
    }
    if (ext == ".gaf" || ext == ".taf" || ext == ".gao" || ext == ".gao2")
        return gaf::parse(bytes, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms).ok();
    if (ext == ".fnt")
        return fnt::parse_fnt(bytes).ok();
    if (ext == ".png")
        return picture(bytes);
    if (ext == ".jpg")
        return jpeg::decode(bytes).error == jpeg::Error::none;
    if (ext == ".pal" && bytes.size() == 1024)
        return palette_sets::build_tables(bytes).ok();
    if (ext == ".pcx" || ext == ".pco" || ext == ".pal")
        return oa::decode_pcx(bytes).ok();
    if (ext == ".alp")
        return bytes.size() == 65536;
    if (ext == ".shd" || ext == ".lht")
        return bytes.size() == 8192;
    if (ext == ".blu" || ext == ".gry")
        return bytes.size() == 256;
    if (ext == ".wav") {
        auto cursor = oa::audio::wave_cursor(bytes.data(), static_cast<uint32_t>(bytes.size()));
        oa::audio::WaveLayout layout{};
        return oa::audio::describe_wave(cursor, layout);
    }
    if (ext == ".mmz")
        return package(bytes);
    if (ext == ".txt" || ext == ".htm" || ext == ".html" || ext == ".byd" || ext == ".def" ||
        ext == ".jje" || ext == ".id")
        return text.find('\0') == std::string_view::npos;
    return exception(name) != nullptr;
}

struct Sweep {
    std::map<std::string, size_t> counts;
    std::set<std::string> models;
    size_t entries{};
    size_t exceptions{};

    /// Prints the path of every exception, including external programs and documents.
    void note(const std::string& name, const char* reason) {
        std::printf("Exception: %s (%s)\n", name.c_str(), reason);
        ++exceptions;
    }

    /// Checks a file and identifies its container on failure.
    void check(const std::string& source, const std::string& name, Bytes bytes) {
        const auto ext = fs::path(name).extension().string();
        ++counts[ext];
        if (const auto* reason = exception(name))
            note(source + "/" + name, reason);
        if (!accepts(name, ext, bytes)) {
            std::fprintf(
                stderr,
                "%s: refused or unclaimed %s (%zu bytes)\n",
                source.c_str(),
                name.c_str(),
                bytes.size()
            );
            OA_CHECK(false);
        } else if (ext == ".3do")
            models.insert(name);
    }

    /// Reads every stored entry, even when another archive wins its name.
    void archive(const std::string& source, const oa::HpiArchive& files) {
        for (const auto& entry : files.entries()) {
            ++entries;
            const auto data = files.read(entry.path);
            if (!data.ok()) {
                std::fprintf(stderr, "%s: cannot read %s\n", source.c_str(), entry.path.c_str());
                OA_CHECK(data.ok());
                continue;
            }
            check(source, fold(entry.path), *data.value);
        }
    }
};

/// Names the non-game material shipped alongside the data.
const char* companion(const std::string& ext) {
    if (ext == ".exe" || ext == ".dll" || ext == ".icd" || ext == ".asi" || ext == ".sys" ||
        ext == ".tsk" || ext == ".ico")
        return "external program, driver or icon";
    if (ext == ".key" || ext == ".esk")
        return "signature material";
    if (ext == ".gif" || ext == ".class" || ext == ".swf")
        return "web artwork, applet or movie";
    if (ext == ".doc" || ext == ".ini")
        return "bundled service documentation or settings";
    if (ext == ".256")
        return "installer bitmap";
    return nullptr;
}

/// Visits the files outside the mounted archives.
void loose_files(Sweep& sweep, const fs::path& root, const oa::AssetStore& store) {
    std::set<fs::path> mounted;
    for (const auto& path : store.mount_paths())
        mounted.insert(path);
    size_t files = 0;
    for (const auto& file : fs::recursive_directory_iterator(root)) {
        if (!file.is_regular_file())
            continue;
        const auto name = fold(file.path().lexically_relative(root).generic_string());
        const auto ext = fs::path(name).extension().string();
        if (!name.ends_with(".ds_store"))
            ++files;
        if (const auto* reason = exception(name)) {
            sweep.note(name, reason);
            continue;
        }
        if (name.ends_with("/profile/achievements.htm")) {
            sweep.note(name, "empty achievements page");
            OA_CHECK(file.file_size() == 0);
            continue;
        }
        // A mounted archive's path has its links followed, and the installation may be behind one.
        if (mounted.contains(fs::weakly_canonical(file.path())))
            continue;
        if (ext == ".kmp" || ext == ".hpi") {
            const auto archive = oa::open_hpi_file(file.path());
            OA_CHECK(archive.ok());
            if (archive.ok())
                sweep.archive(name, *archive.value);
            continue;
        }
        if (ext == ".bik") {
            ++sweep.counts[ext];
            const auto movie = fold(file.path().filename().string());
            if (movie == "ftuimovie2.bik" || movie == "ftuimovie3.bik" ||
                movie == "ftuimovie4.bik" || movie == "ftuimovie5.bik")
                sweep.note(name, "continuation decoded with ftuimovie1.bik");
            continue;
        }
        if (const auto* reason = companion(ext)) {
            sweep.note(name, reason);
            continue;
        }
        if (ext == ".def" || ext == ".byd" || ext == ".jje")
            sweep.note(name, "optional lobby data checked as plain text");
        else if (ext == ".id" || ext == ".htm" || ext == ".html" || ext == ".txt")
            sweep.note(name, "bundled document checked as plain text");
        std::ifstream input(file.path(), std::ios::binary);
        std::vector<uint8_t> bytes(static_cast<size_t>(file.file_size()));
        input.read(
            reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
        OA_CHECK(input.good());
        sweep.check("loose", name, bytes);
    }
    std::printf("Installed files: %zu\n", files);
    OA_CHECK(files == 776);
}

} // namespace

/// Sweeps the reference installation and checks coverage.
int main() {
    const auto root = oa::test::require_kingdoms_game_directory("Kingdoms installed content");
    oa::AssetStore store(root);
    store.discover(oa::kingdoms_discovery_plan());
    Sweep sweep;
    OA_CHECK(store.mount_paths().size() == 16);
    for (size_t i = 0; i < store.mount_paths().size(); ++i)
        sweep.archive(store.mount_paths()[i].filename().string(), store.mounted(i));
    OA_CHECK(sweep.entries == 12448);
    const auto models = store.list_effective_recursive("", ".3do", false);
    OA_CHECK(models.size() == 447);
    for (const auto& model : models) {
        const auto data = store.read(model);
        OA_CHECK(sweep.models.contains(fold(model)));
        OA_CHECK(objects3d::load_3do(std::as_bytes(std::span(data.bytes))).ok());
    }
    loose_files(sweep, root, store);
    OA_CHECK(sweep.entries == 15820);
    for (const auto& [ext, count] : sweep.counts)
        std::printf("%s: %zu\n", ext.c_str(), count);
    std::printf(
        "Archive entries: %zu, distinct models: %zu, exceptions: %zu\n",
        sweep.entries,
        sweep.models.size(),
        sweep.exceptions
    );
    OA_CHECK(sweep.models.size() == 447);
    OA_CHECK(sweep.counts[".bik"] == 106);
    return oa::test::check_exit_status();
}
