// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A graphics pack installed into a scratch Graphics folder: a file the player
// opened asks, a catalogue package installs with no question, and the folder
// then reads as that pack. An unknown manifest key, a file the pack does not
// name, and a named file that is missing or the wrong size are refused.
// PLAY NOW is not offered.

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/base/sha256.hpp"
#include "oa/formats/zip.hpp"
#include "oa/test/check.hpp"
#include "oa/test/glb.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace install = oa::app::package_install;
namespace packs = install::oagfx;
namespace zip = oa::formats::zip;
using install::Change;

/// Returns the kind the tests install, whose words the prompts show.
///
/// @return the graphics pack kind
const install::PackageKind& tested_kind() {
    return *install::find_kind("oagfx");
}

/// The pack the tests install.
constexpr std::string_view kId = "example-units";

/// A 2 by 2 rgba8 picture: sixteen bytes.
constexpr std::string_view kPicture = "0123456789abcdef";

/// A manifest that names one texture.
constexpr std::string_view kManifest = R"(oagfx: 1
id: example-units
name: Example units
version: "1.0"
author:
  name: Ada
licence: Original work.
assets:
  - original: textures/armcom.rgba
    file: textures/armcom.rgba
    role: texture
    format: rgba8
    width: 2
    height: 2
)";

/// A scratch folder, deleted when the test ends.
class Scratch {
  public:

    Scratch() : path_(oa::test::make_scratch_directory("oa-package-install-oagfx-")) {}

    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    [[nodiscard]] const fs::path& path() const { return path_; }

  private:

    fs::path path_;
};

/// One file of a package.
struct Piece {
    std::string name{};
    std::vector<uint8_t> bytes{};
};

/// Returns text as bytes.
///
/// @param text the text
/// @return its bytes
std::vector<uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

/// Writes a stored archive.
///
/// @param file where it goes
/// @param pieces its files
void write_zip(const fs::path& file, const std::vector<Piece>& pieces) {
    std::vector<zip::NewEntry> entries;
    entries.reserve(pieces.size());
    for (const Piece& piece : pieces)
        entries.push_back({piece.name, piece.bytes});
    std::vector<uint8_t> archive;
    zip::ZipError error{};
    OA_CHECK(zip::write_archive(entries, archive, error));
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(
        reinterpret_cast<const char*>(archive.data()), static_cast<std::streamsize>(archive.size())
    );
    OA_CHECK(static_cast<bool>(out));
}

/// The files a good pack holds. The picture's archive name differs in case.
///
/// @param manifest the manifest text
/// @return the package's files
std::vector<Piece> good_pieces(std::string_view manifest = kManifest) {
    return {
        {"oagfx.yaml", bytes_of(manifest)},
        {"Textures/Armcom.RGBA", bytes_of(kPicture)},
    };
}

/// A catalogue origin for the pack.
///
/// @param registry the registry
/// @return the origin
install::Origin catalogue_origin(std::string registry) {
    install::Origin origin{};
    origin.kind = install::OriginKind::catalogue;
    origin.registry = std::move(registry);
    origin.catalogue_id = std::string(kId);
    origin.release = 1;
    origin.installed = "2000-01-01";
    return origin;
}

/// A file origin with the date the checks record.
///
/// @return the origin
install::Origin file_origin() {
    install::Origin origin{};
    origin.installed = "2000-01-01";
    return origin;
}

/// What an install did.
struct Installed {
    install::InstallPlan plan{};
    install::ChangeResult result{};
    install::Problem problem{};
    install::Incoming incoming{};
};

/// Opens a package, plans it and, when asked, puts the change in place.
///
/// @param file the package
/// @param graphics the Graphics folder
/// @param origin where it came from
/// @param commit the change to make; nothing plans only
/// @return what it did
Installed open_and_plan(
    const fs::path& file,
    const fs::path& graphics,
    const install::Origin& origin,
    const Change* commit
) {
    Installed done{};
    const install::PackageKind* kind = install::find_kind("oagfx");
    OA_CHECK(kind != nullptr);
    if (kind == nullptr)
        return done;
    const auto opened = install::open_package(file);
    if (!opened.package) {
        done.problem = opened.problem;
        return done;
    }
    install::Incoming incoming = opened.package->incoming;
    incoming.origin = origin;
    done.incoming = incoming;
    done.plan = packs::plan_install(incoming, install::folder_hooks(*kind, graphics));
    if (commit == nullptr)
        return done;
    const std::string folder =
        *commit == Change::install && !done.plan.alongside.empty() && done.plan.target.empty()
            ? done.plan.alongside
            : done.plan.target;
    const install::InstalledPackage expected = done.plan.replacing || *commit != Change::install
                                                   ? done.plan.installed
                                                   : install::InstalledPackage{};
    install::Unpacking unpacking;
    if (!unpacking.start(*opened.package, graphics, folder, expected, origin, done.problem))
        return done;
    auto step = zip::StreamStep::more;
    while (step == zip::StreamStep::more)
        step = unpacking.step(uint64_t{1} << 20, done.problem);
    if (step != zip::StreamStep::done) {
        unpacking.cancel();
        return done;
    }
    install::ChangeOptions options{};
    options.expected = expected;
    options.first_retry_ms = 0;
    done.result = install::commit_change(*kind, graphics, folder, *commit, options);
    install::Discarder discarder;
    discarder.add(done.result.discards);
    discarder.add(unpacking.discards());
    while (discarder.step()) {
    }
    return done;
}

/// Tells whether a prompt offers PLAY NOW.
///
/// @param prompt the prompt
/// @return true when a button answers play now
bool offers_play(const install::PackagePrompt& prompt) {
    for (const install::Answer answer : prompt.answers)
        if (answer == install::Answer::play_now)
            return true;
    return false;
}

/// Tells whether a question lists a phrase.
///
/// @param prompt the question
/// @param phrase the text
/// @return true when a paragraph holds it
bool lists(const install::PackagePrompt& prompt, std::string_view phrase) {
    for (const auto& paragraph : prompt.prompt.paragraphs) {
        if (paragraph.text.find(phrase) != std::string::npos)
            return true;
    }
    return false;
}

/// Requires a refusal whose sentence holds a phrase, and that Graphics is untouched.
///
/// @param scratch the scratch folder
/// @param pieces the package
/// @param phrase the sentence holds this
/// @param refusal why
void expect_refused(
    const Scratch& scratch,
    std::vector<Piece> pieces,
    std::string_view phrase,
    install::Refusal refusal
) {
    const fs::path file = scratch.path() / "refused.oagfx";
    const fs::path graphics = scratch.path() / "untouched" / "Graphics";
    write_zip(file, pieces);
    const auto opened = install::open_package(file);
    OA_CHECK(!opened.package);
    OA_CHECK(opened.problem.refusal == refusal);
    const std::string sentence = install::refusal_text(tested_kind(), opened.problem);
    OA_CHECK(sentence.find(phrase) != std::string::npos);
    OA_CHECK(!fs::exists(graphics));
}

void test_file_asks_and_catalogue_installs(const Scratch& scratch) {
    const fs::path graphics = scratch.path() / "Graphics";
    const fs::path file = scratch.path() / "example-units.oagfx";
    write_zip(file, good_pieces());

    const Installed asked = open_and_plan(file, graphics, file_origin(), nullptr);
    OA_CHECK(asked.plan.kind == install::PlanKind::ask_install);
    OA_CHECK(asked.plan.target == kId && asked.plan.alongside == kId);
    const install::PackagePrompt question = install::question_prompt(
        tested_kind(), asked.plan, asked.incoming, "example-units.oagfx", graphics, true
    );
    OA_CHECK(question.prompt.title == "INSTALL GRAPHICS PACK");
    OA_CHECK(lists(question, "Install the graphics pack Example units 1.0?"));
    OA_CHECK(!offers_play(question));

    const Change install_change = Change::install;
    const Installed from_file = open_and_plan(file, graphics, file_origin(), &install_change);
    OA_CHECK(from_file.result.changed);
    const fs::path folder = graphics / std::string(kId);
    const install::InstalledPackage recorded = packs::read_installed(folder);
    OA_CHECK(recorded.id == kId);
    OA_CHECK(recorded.supported_games == std::vector<std::string>{"totala"});
    const install::PackagePrompt installed =
        install::installed_prompt(tested_kind(), from_file.incoming, folder, true);
    OA_CHECK(installed.prompt.title == "GRAPHICS PACK INSTALLED");
    OA_CHECK(lists(installed, "does not change the game"));
    OA_CHECK(!offers_play(installed));

    const fs::path second = scratch.path() / "catalogue" / "example-units.oagfx";
    const fs::path catalogue_root = scratch.path() / "catalogue" / "Graphics";
    write_zip(second, good_pieces());
    const Installed from_catalogue =
        open_and_plan(second, catalogue_root, catalogue_origin("ridge"), &install_change);
    OA_CHECK(from_catalogue.plan.kind == install::PlanKind::install);
    OA_CHECK(!from_catalogue.plan.replacing);
    OA_CHECK(from_catalogue.result.changed);
    OA_CHECK(packs::read_installed(catalogue_root / std::string(kId)).id == kId);
}

void test_refuses(const Scratch& scratch) {
    expect_refused(
        scratch,
        good_pieces(
            "oagfx: 1\nid: example-units\nname: Example units\nversion: \"1.0\"\n"
            "author:\n  name: Ada\ngame: totala\nbrand: example\n"
        ),
        "Its oagfx.yaml has errors:",
        install::Refusal::manifest_errors
    );
    std::vector<Piece> extra = good_pieces();
    extra.push_back({"notes.txt", bytes_of("a note\n")});
    expect_refused(
        scratch,
        extra,
        "outside the files a graphics pack may hold",
        install::Refusal::outside_layout
    );
    expect_refused(
        scratch,
        {{"oagfx.yaml", bytes_of(kManifest)}},
        "does not hold that file",
        install::Refusal::missing_entry
    );
    expect_refused(
        scratch,
        {{"oagfx.yaml", bytes_of(kManifest)}, {"textures/armcom.rgba", bytes_of("short")}},
        "does not hold that file",
        install::Refusal::missing_entry
    );
    const std::string kingdoms = std::string{kManifest} + "supportedGames: [kingdoms]\n";
    expect_refused(scratch, good_pieces(kingdoms), "this package is for", install::Refusal::unfit);
}

/// A manifest that names one model and the pack's own picture for it.
constexpr std::string_view kModelManifest = R"(oagfx: 1
id: example-units
name: Example units
version: "1.0"
author:
  name: Ada
licence: Original work.
assets:
  - original: objects3d/lode.3do
    file: objects3d/lode.glb
    role: model
    surfaces:
      - material: body
        texture: example-units/body
  - original: example-units/body
    file: textures/body.rgba
    role: texture
    width: 2
    height: 2
)";

/// A model whose surfaces do not fit its file is refused before anything is
/// written, naming the file and the material.
void test_model_surfaces(const Scratch& scratch) {
    using oa::test::painted_triangle_glb;
    using oa::test::PaintedTriangle;
    const auto pieces = [](const PaintedTriangle& model,
                           std::string_view manifest = kModelManifest) {
        return std::vector<Piece>{
            {"oagfx.yaml", bytes_of(manifest)},
            {"objects3d/lode.glb", painted_triangle_glb(model)},
            {"textures/body.rgba", bytes_of(kPicture)},
        };
    };
    const fs::path file = scratch.path() / "surfaces.oagfx";
    write_zip(file, pieces({}));
    OA_CHECK(install::open_package(file).package.has_value());

    const auto refused = [&](const PaintedTriangle& model, std::string_view sentence) {
        expect_refused(scratch, pieces(model), sentence, install::Refusal::unfit);
    };
    PaintedTriangle model;
    model.materials = R"([{"name":"Body"}])";
    refused(
        model, "The model objects3d/lode.glb has no material \"body\", which its surfaces list."
    );
    model.materials = R"([{"name":"body"},{"name":"glyph"}])";
    model.primitive = R"(,"material":1)";
    refused(
        model,
        "The model objects3d/lode.glb has a part of the material \"glyph\", which its surfaces "
        "do not list."
    );
    model = {};
    model.attributes = R"("POSITION":0)";
    refused(
        model,
        "The model objects3d/lode.glb has a part of the material \"body\" with no picture "
        "coordinates (TEXCOORD_0)."
    );
    model = {};
    model.materials = R"([{"name":"body","alphaMode":"BLEND"}])";
    refused(
        model,
        "The model objects3d/lode.glb cannot be read: a material's alphaMode is not OPAQUE or "
        "MASK."
    );

    // The same file is taken as it was before when the manifest lists no surfaces.
    std::string plain{kModelManifest};
    const std::string_view listed =
        "    surfaces:\n      - material: body\n        texture: example-units/body\n";
    plain.erase(plain.find(listed), listed.size());
    write_zip(file, pieces(model, plain));
    OA_CHECK(install::open_package(file).package.has_value());

    // A picture the surfaces name and the package does not hold.
    std::vector<Piece> missing = pieces({});
    missing.pop_back();
    expect_refused(
        scratch,
        missing,
        "The pack names textures/body.rgba, and it does not hold that file.",
        install::Refusal::missing_entry
    );
    // A picture the surfaces name and the manifest does not list.
    std::string unlisted{kModelManifest};
    unlisted.replace(unlisted.find("- original: example-units/body"), 30, "- original: other/body");
    write_zip(file, pieces({}, unlisted));
    const auto opened = install::open_package(file);
    OA_CHECK(!opened.package && opened.problem.refusal == install::Refusal::manifest_errors);
    OA_CHECK(
        opened.problem.lines.size() == 1 &&
        opened.problem.lines[0].starts_with("oagfx.yaml:14:18: assets[0].surfaces[0].texture: ")
    );
}

} // namespace

int main() {
    const Scratch scratch;
    test_file_asks_and_catalogue_installs(scratch);
    test_refuses(scratch);
    test_model_surfaces(scratch);
    return oa::test::check_exit_status();
}
