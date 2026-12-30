// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each kind of package says while it is installed, and the questions a
// mod, a language and an expansion ask in their own way. prompts.cpp shows
// these words. Each text is in English; it is looked up in the interface
// catalogue, then filled, when it is shown.

#include "kind_words.hpp"
#include "prompt_text.hpp"

#include <string>
#include <string_view>

namespace oa::app::package_install::kind_words {

using detail::fill;
using detail::text_of;
using detail::tr;
using detail::word;

namespace {

/// The question that installs the same version again.
constexpr std::string_view install_again = word(
    "{title} {version}, revision {revision}, is already installed. Install its files again "
    "from {file}?"
);

/// The version kept, for every kind but a mod.
constexpr KeptWords kept_aside{
    .installed = word("The version installed is kept, and can be brought back."),
    .removed = word("The version kept ({backup}) is removed."),
    .removed_unread = word("The version kept, which cannot be read, is removed."),
    .stays_unread = word("The version kept stays."),
    .updated = word("{title} is now {new}. {old} is kept, and can be brought back."),
    .rolled_back = word("{title} is back to {new}. {old} is kept, and can be brought back."),
};

/// A mod's version kept for Roll back in the Library.
constexpr KeptWords kept_for_roll_back{
    .installed =
        word("The version installed is kept, and Roll back in the Library brings it back."),
    .installed_revision =
        word("Revision {installed} is kept, and Roll back in the Library brings it back."),
    .removed = word("The folder kept for Roll back ({backup}) is removed."),
    .removed_unread =
        word("The folder kept for Roll back, which holds no mod that can be read, is removed."),
    .stays_unread = word("The folder kept for Roll back stays."),
    .updated =
        word("{title} is now {new}. {old} is kept, and Roll back in the Library brings it back."),
    .rolled_back = word("{title} is back to {new}. {old} is kept, and Roll back brings it back."),
};

/// The sentence for a package that is not an expansion's.
constexpr std::string_view not_an_expansion = word("It is not one of the game's expansions.");

constexpr RefusalWords mod_refusals[] = {
    {Refusal::no_manifest,
     word("It holds no oamod.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oamod.yaml is larger than 256 KiB.")},
    {Refusal::manifest_errors, word("Its oamod.yaml has errors:")},
    {Refusal::too_large, word("It unpacks to {size}, more than the {limit} a mod may take.")},
    {Refusal::bomb, word("It unpacks to {size} from {packed}, far more than a mod's files take.")},
    {Refusal::too_many_folders,
     word("It holds more than {limit} folders, more than a mod may take.")},
    {Refusal::no_space,
     word("It needs {size} free, and the disk holding your Mods folder has {free}.")},
    {Refusal::no_free_folder, word("Your Mods folder has no free folder name for it.")},
    {Refusal::changed,
     word(
         "Your Mods folder changed while this mod was being installed; nothing was "
         "changed. Open the file again."
     )},
    {Refusal::busy,
     word(
         "Another copy of Open Annihilation is changing your Mods folder. Try again "
         "once it has finished."
     )},
};

constexpr RefusalWords map_refusals[] = {
    {Refusal::no_manifest,
     word("It holds no oamap.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oamap.yaml is larger than 256 KiB.")},
    {Refusal::manifest_errors, word("Its oamap.yaml has errors:")},
    {Refusal::too_large, word("It unpacks to {size}, more than the {limit} a map pack may take.")},
    {Refusal::bomb,
     word("It unpacks to {size} from {packed}, far more than a map pack's files take.")},
    {Refusal::too_many_folders,
     word("It holds more than {limit} folders, more than a map pack may take.")},
    {Refusal::no_space,
     word("It needs {size} free, and the disk holding your Maps folder has {free}.")},
    {Refusal::no_free_folder, word("Your Maps folder has no free folder name for it.")},
    {Refusal::changed,
     word(
         "Your Maps folder changed while this map pack was being installed; nothing was "
         "changed. Open the file again."
     )},
    {Refusal::busy,
     word(
         "Another copy of Open Annihilation is changing your Maps folder. Try again "
         "once it has finished."
     )},
    {Refusal::not_a_pack,
     word("The folder {name} does not hold this map pack. It is left as it is.")},
    {Refusal::missing_entry, word("The pack lists {name}, which it does not hold.")},
    {Refusal::stray_file, word("The pack holds {name}, which no map uses.")},
    {Refusal::outside_folder,
     word(
         "The pack holds {name}, which no map uses: it is outside the folders a map "
         "pack may hold."
     )},
    {Refusal::preview_unreadable, word("The preview {name} is not a PNG.")},
    {.refusal = Refusal::preview_too_big,
     .text = word("The preview {name} is larger than 2 MiB."),
     .detail_first = true},
    {.refusal = Refusal::unfit,
     .text = word("A map in the pack does not fit the base game."),
     .detail_first = true},
};

constexpr RefusalWords language_refusals[] = {
    {Refusal::no_manifest, word("It holds no language.yaml.")},
    {.refusal = Refusal::manifest_errors,
     .text = word("Its language.yaml has errors."),
     .detail_first = true},
    {Refusal::font_missing, word("It lists a font it does not hold: {name}.")},
    {Refusal::font_unreadable,
     word("Its font {name} cannot be opened."),
     word("A font in the pack cannot be opened.")},
    {.refusal = Refusal::warmup_invalid,
     .text = word("Its warm-up text cannot be read."),
     .detail_first = true},
    {.refusal = Refusal::table_errors,
     .text = word("A table in the pack does not parse."),
     .detail_first = true},
};

constexpr RefusalWords expansion_refusals[] = {
    {Refusal::damaged,
     word("The file {name} is not the expansion's file."),
     word("It is damaged.")},
    {Refusal::no_manifest,
     word("It holds no oaexp.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oaexp.yaml is larger than 256 KiB.")},
    {Refusal::manifest_errors, word("Its oaexp.yaml has errors.")},
    {Refusal::path_too_long, word("It cannot be read.")},
    {Refusal::missing_entry, word("The expansion is missing {name}.")},
    {Refusal::stray_file, word("The expansion holds {name}, which it does not have.")},
    {Refusal::unknown_kind, not_an_expansion},
};

constexpr RefusalWords mutator_refusals[] = {
    {Refusal::no_manifest,
     word("It holds no oamut.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oamut.yaml is larger than 256 KiB.")},
    {Refusal::manifest_errors, word("Its oamut.yaml has errors:")},
    {Refusal::too_large, word("It unpacks to {size}, more than the {limit} a mutator may take.")},
    {Refusal::bomb,
     word("It unpacks to {size} from {packed}, far more than a mutator's files take.")},
    {Refusal::too_many_folders,
     word("It holds more than {limit} folders, more than a mutator may take.")},
    {Refusal::no_space,
     word("It needs {size} free, and the disk holding your Mutators folder has {free}.")},
    {Refusal::no_free_folder, word("Your Mutators folder has no free folder name for it.")},
    {Refusal::changed,
     word(
         "Your Mutators folder changed while this mutator was being installed; nothing "
         "was changed. Open the file again."
     )},
    {Refusal::busy,
     word(
         "Another copy of Open Annihilation is changing your Mutators folder. Try again "
         "once it has finished."
     )},
    {Refusal::not_a_pack,
     word("The folder {name} does not hold this mutator. It is left as it is.")},
    {Refusal::precompiled, word("{name} is precompiled Lua. A mutator holds Lua source only.")},
    {Refusal::outside_layout,
     word("The package holds {name}, outside the folders a mutator may hold.")},
};

constexpr RefusalWords brain_refusals[] = {
    {Refusal::no_manifest,
     word("It holds no oabrain.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oabrain.yaml is larger than 256 KiB.")},
    {Refusal::manifest_errors, word("Its oabrain.yaml has errors:")},
    {Refusal::too_large, word("It unpacks to {size}, more than the {limit} a brain may take.")},
    {Refusal::bomb,
     word("It unpacks to {size} from {packed}, far more than a brain's files take.")},
    {Refusal::too_many_folders,
     word("It holds more than {limit} folders, more than a brain may take.")},
    {Refusal::no_space,
     word("It needs {size} free, and the disk holding your Brains folder has {free}.")},
    {Refusal::no_free_folder, word("Your Brains folder has no free folder name for it.")},
    {Refusal::changed,
     word(
         "Your Brains folder changed while this brain was being installed; nothing was "
         "changed. Open the file again."
     )},
    {Refusal::busy,
     word(
         "Another copy of Open Annihilation is changing your Brains folder. Try again "
         "once it has finished."
     )},
    {Refusal::not_a_pack, word("The folder {name} does not hold this brain. It is left as it is.")},
    {Refusal::precompiled, word("{name} is precompiled Lua. A brain holds Lua source only.")},
    {Refusal::outside_layout,
     word("The package holds {name}, outside the files a brain may hold.")},
    {Refusal::network_missing, word("Its network {name} is missing.")},
    {Refusal::networks_too_large,
     word("Its networks take {size}, more than the {limit} a brain may hold.")},
    {Refusal::data_too_large, word("Its table {name} is larger than 4 MiB.")},
    {Refusal::network_mismatch,
     word("Its network {name} does not match the SHA-256 its oabrain.yaml gives.")},
};

constexpr RefusalWords key_layout_refusals[] = {
    {Refusal::no_manifest,
     word("It holds no oakeys.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oakeys.yaml is larger than 256 KiB.")},
    {Refusal::manifest_errors, word("Its oakeys.yaml has errors:")},
    {Refusal::too_large,
     word("It unpacks to {size}, more than the {limit} a key layout may take.")},
    {Refusal::bomb,
     word("It unpacks to {size} from {packed}, far more than a key layout's files take.")},
    {Refusal::too_many_folders,
     word("It holds more than {limit} folders, more than a key layout may take.")},
    {Refusal::no_space,
     word("It needs {size} free, and the disk holding your Keys folder has {free}.")},
    {Refusal::no_free_folder, word("Your Keys folder has no free folder name for it.")},
    {Refusal::changed,
     word(
         "Your Keys folder changed while this key layout was being installed; nothing "
         "was changed. Open the file again."
     )},
    {Refusal::busy,
     word(
         "Another copy of Open Annihilation is changing your Keys folder. Try again "
         "once it has finished."
     )},
    {Refusal::not_a_pack,
     word("The folder {name} does not hold this key layout. It is left as it is.")},
    {Refusal::outside_layout,
     word("The package holds {name}, outside the files a key layout may hold.")},
};

constexpr RefusalWords graphics_refusals[] = {
    {Refusal::no_manifest,
     word("It holds no oagfx.yaml at its top, or in a single folder at its top.")},
    {Refusal::manifest_too_large, word("Its oagfx.yaml is larger than 8 MiB.")},
    {Refusal::manifest_errors, word("Its oagfx.yaml has errors:")},
    {Refusal::too_large,
     word("It unpacks to {size}, more than the {limit} a graphics pack may take.")},
    {Refusal::bomb,
     word(
         "It unpacks to {size} from {packed}, far more than a graphics pack's files "
         "take."
     )},
    {Refusal::too_many_folders,
     word("It holds more than {limit} folders, more than a graphics pack may take.")},
    {Refusal::no_space,
     word("It needs {size} free, and the disk holding your Graphics folder has {free}.")},
    {Refusal::no_free_folder, word("Your Graphics folder has no free folder name for it.")},
    {Refusal::changed,
     word(
         "Your Graphics folder changed while this graphics pack was being installed; "
         "nothing was changed. Open the file again."
     )},
    {Refusal::busy,
     word(
         "Another copy of Open Annihilation is changing your Graphics folder. Try again "
         "once it has finished."
     )},
    {Refusal::not_a_pack,
     word("The folder {name} does not hold this graphics pack. It is left as it is.")},
    {Refusal::missing_entry, word("The pack names {name}, and it does not hold that file.")},
    {.refusal = Refusal::unfit, .text = word("It cannot be read."), .detail_first = true},
    {Refusal::outside_layout,
     word("The package holds {name}, outside the files a graphics pack may hold.")},
};

constexpr RefusalWords shader_refusals[] = {
    {Refusal::no_manifest,
     word("The package needs oashader.yaml at its top or inside one top folder.")},
    {Refusal::manifest_too_large, word("The shader manifest is larger than 64 KiB.")},
    {Refusal::manifest_errors, word("Check oashader.yaml.")},
    {Refusal::outside_layout,
     word("Only oashader.yaml and its source file belong in the package. Remove {file}.")},
    {.refusal = Refusal::missing_entry, .text = {}, .detail_first = true},
    {.refusal = Refusal::unfit, .text = {}, .detail_first = true},
    {Refusal::not_a_pack,
     word("The folder {name} does not hold this shader. It is left as it is.")},
    {Refusal::too_large, word("The shader package is too large to unpack.")},
    {Refusal::too_many_folders, word("The shader package is too large to unpack.")},
    {Refusal::bomb, word("The shader package is too large to unpack.")},
    {Refusal::no_space, word("There is too little space on the disk holding your Shaders folder.")},
    {Refusal::no_free_folder, word("Your Shaders folder has no free folder name for it.")},
    {Refusal::busy, word("Another copy of Open Annihilation is changing your Shaders folder.")},
    {Refusal::changed, word("The shader changed during installation. Open the file again.")},
};

/// Asks about a mod where another kind does not: Install alongside is offered
/// beside another version and beside a folder that holds something else.
///
/// @param plan the plan
/// @param incoming the mod
/// @param root the Mods folder
/// @param played the target is the mod the game plays now
/// @param[in,out] made the question
/// @return false for the questions every kind asks
bool mod_question(
    const InstallPlan& plan,
    const Incoming& incoming,
    const std::filesystem::path& root,
    bool played,
    PackagePrompt& made
) {
    using detail::add_button;
    auto& text = made.prompt.paragraphs;
    const auto alongside = [&] {
        return detail::shown_path(root / detail::path_of(plan.alongside));
    };
    switch (plan.kind) {
    case PlanKind::ask_update:
    case PlanKind::ask_reinstall:
    case PlanKind::ask_install:
        return false;
    case PlanKind::ask_version: {
        made.prompt.title = tr("ANOTHER VERSION");
        const std::string& installed = plan.installed.version;
        text.push_back(text_of(fill(
            "{title} {installed} is installed. Replace it with {incoming}, or install "
            "{incoming} alongside it?",
            {{"title", incoming.name}, {"installed", installed}, {"incoming", incoming.version}}
        )));
        detail::add_replaced(
            made,
            mod,
            plan,
            fill(
                "Replacing keeps {installed}, and Roll back in the Library brings it back.",
                {{"installed", installed}}
            ),
            played
        );
        text.push_back(text_of(fill(
            "Alongside, {incoming} goes in a folder of its own:", {{"incoming", incoming.version}}
        )));
        text.push_back(alongside());
        add_button(made, detail::cancel_caption, Answer::cancel);
        add_button(made, detail::alongside_caption, Answer::alongside);
        add_button(made, detail::replace_caption, Answer::replace, true);
        detail::set_keys(
            made, Answer::cancel, Answer::replace, plan.backup ? Answer::cancel : Answer::replace
        );
        return true;
    }
    case PlanKind::ask_alongside:
    case PlanKind::install:
    case PlanKind::refuse:
        break;
    }
    made.prompt.title = tr("FOLDER IN USE");
    text.push_back(text_of(fill(
        "Your Mods folder already has a folder named {folder} that does not hold {title}. It "
        "is left as it is.",
        {{"folder", incoming.id}, {"title", incoming.name}}
    )));
    text.push_back(text_of(fill(
        "Install {title} {version} alongside it, in a folder of its own?",
        {{"title", incoming.name}, {"version", incoming.version}}
    )));
    text.push_back(alongside());
    detail::add_choice(made, detail::alongside_caption, Answer::alongside, false);
    return true;
}

/// Says that a map does not fit by the reader's own lines when it gives no detail.
///
/// @param problem the problem
/// @return the lines in one sentence; empty for any other refusal
std::string map_refusal(const Problem& problem) {
    std::string text;
    if (problem.refusal == Refusal::unfit && problem.detail.empty())
        for (const std::string& line : problem.lines)
            text += (text.empty() ? "" : " ") + line;
    return text;
}

/// Asks to replace a language, or a folder that does not hold it.
///
/// @param plan the plan
/// @param incoming the language
/// @param file_name the package's name
/// @return the sentence
std::string
language_replace(const InstallPlan& plan, const Incoming& incoming, std::string_view file_name) {
    const InstalledPackage& installed = plan.installed;
    if (installed.kind == FolderKind::package)
        return fill(
            "{title} {installed} is installed. Replace it with {incoming} from {file}?",
            {{"title", installed.name.empty() ? incoming.name : installed.name},
             {"installed", installed.version},
             {"incoming", incoming.version},
             {"file", std::string(file_name)}}
        );
    return fill(
        "The folder {tag} does not hold this language. Replace it with {endonym} ({english}) "
        "from {file}? It is kept, and can be brought back.",
        {{"tag", incoming.id},
         {"endonym", incoming.name},
         {"english", incoming.english_name.empty() ? incoming.id : incoming.english_name},
         {"file", std::string(file_name)}}
    );
}

/// Asks to install an expansion; every plan asks the same.
///
/// @param incoming the expansion
/// @param[in,out] made the question
/// @return true
bool expansion_question(
    const InstallPlan&,
    const Incoming& incoming,
    const std::filesystem::path&,
    bool,
    PackagePrompt& made
) {
    made.prompt.title = tr("INSTALLING EXPANSION");
    made.prompt.paragraphs.push_back(
        text_of(fill("Install the expansion {name}?", {{"name", incoming.name}}))
    );
    detail::add_choice(made, detail::install_caption, Answer::ok, true);
    return true;
}

/// Tells a package that is not an expansion's from a manifest with errors.
///
/// @param problem the problem
/// @return the sentence; empty for any other refusal
std::string expansion_refusal(const Problem& problem) {
    return problem.refusal == Refusal::manifest_errors && problem.detail == not_an_expansion
               ? tr(not_an_expansion)
               : std::string{};
}

} // namespace

const KindWords mod{
    .installing_title = word("INSTALLING MOD"),
    .update_title = word("UPDATE MOD"),
    .reinstall_title = word("ALREADY INSTALLED"),
    .installed_title = word("MOD INSTALLED"),
    .updated_title = word("MOD UPDATED"),
    .refused_title = word("MOD NOT INSTALLED"),
    .reinstall_question = install_again,
    .installed_text = word("{title} {version} is installed in your Mods folder:"),
    .how_to_play = word("Choose it with Play now in the Library to play it."),
    .how_to_play_now =
        word("Choose Play now to play it, or choose it later with Play now in the Library."),
    .played_text = word("The game reloads its data for the mod and returns to the main menu."),
    .kept = &kept_for_roll_back,
    .refusals = mod_refusals,
    .updates_revisions = true,
    .offers_play_now = true,
    .question = &mod_question,
};

const KindWords map{
    .installing_title = word("INSTALLING MAP PACK"),
    .install_title = word("INSTALL MAP PACK"),
    .update_title = word("UPDATE MAP PACK"),
    .reinstall_title = word("REINSTALL MAP PACK"),
    .replace_title = word("REPLACE MAP PACK"),
    .installed_title = word("MAP PACK INSTALLED"),
    .updated_title = word("MAP PACK UPDATED"),
    .refused_title = word("MAP PACK NOT INSTALLED"),
    .install_question = word("Install the map pack {name} {version} ({n} maps)?"),
    .reinstall_question = install_again,
    .installed_text = word("{title} {version} is installed in your Maps folder:"),
    .kept = &kept_aside,
    .refusals = map_refusals,
    .updates_revisions = true,
    .offers_play_now = true,
    .refusal = &map_refusal,
};

const KindWords language{
    .installing_title = word("INSTALLING LANGUAGE"),
    .install_title = word("INSTALL LANGUAGE"),
    .update_title = word("UPDATE LANGUAGE"),
    .reinstall_title = word("REINSTALL LANGUAGE"),
    .replace_title = word("REPLACE LANGUAGE"),
    .installed_title = word("LANGUAGE INSTALLED"),
    .updated_title = word("LANGUAGE UPDATED"),
    .refused_title = word("LANGUAGE NOT INSTALLED"),
    .install_question = word("Install the language {endonym} ({english})?"),
    .reinstall_question = install_again,
    .installed_text =
        word("{endonym} ({english}) {version} is installed in your Languages folder:"),
    .kept = &kept_aside,
    .refusals = language_refusals,
    .rest = &mod,
    .updates_revisions = true,
    .detail_is_whole = true,
    .replace_question = &language_replace,
};

const KindWords expansion{
    .installing_title = word("INSTALLING EXPANSION"),
    .installed_title = word("EXPANSION INSTALLED"),
    .refused_title = word("EXPANSION NOT INSTALLED"),
    .installed_text = word("{name} is installed. Turn it on in the Library."),
    .refusals = expansion_refusals,
    .no_progress = true,
    .quiet_failure = true,
    .question = &expansion_question,
    .refusal = &expansion_refusal,
};

const KindWords mutator{
    .installing_title = word("INSTALLING MUTATOR"),
    .install_title = word("INSTALL MUTATOR"),
    .update_title = word("UPDATE MUTATOR"),
    .reinstall_title = word("REINSTALL MUTATOR"),
    .replace_title = word("REPLACE MUTATOR"),
    .installed_title = word("MUTATOR INSTALLED"),
    .updated_title = word("MUTATOR UPDATED"),
    .refused_title = word("MUTATOR NOT INSTALLED"),
    .install_question = word("Install the mutator {name} {version}?"),
    .reinstall_question = install_again,
    .installed_text = word(
        "{name} is installed. Turn it on with the Mutators button when you set up a "
        "game."
    ),
    .kept = &kept_aside,
    .refusals = mutator_refusals,
};

const KindWords brain{
    .installing_title = word("INSTALLING BRAIN"),
    .install_title = word("INSTALL BRAIN"),
    .update_title = word("UPDATE BRAIN"),
    .reinstall_title = word("REINSTALL BRAIN"),
    .replace_title = word("REPLACE BRAIN"),
    .installed_title = word("BRAIN INSTALLED"),
    .updated_title = word("BRAIN UPDATED"),
    .refused_title = word("BRAIN NOT INSTALLED"),
    .install_question = word("Install the brain {name} {version}?"),
    .reinstall_question = install_again,
    .installed_text =
        word("{name} is installed. Choose it for a computer player when you set up a game."),
    .kept = &kept_aside,
    .refusals = brain_refusals,
};

const KindWords key_layout{
    .installing_title = word("INSTALLING KEY LAYOUT"),
    .install_title = word("INSTALL KEY LAYOUT"),
    .update_title = word("UPDATE KEY LAYOUT"),
    .reinstall_title = word("REINSTALL KEY LAYOUT"),
    .replace_title = word("REPLACE KEY LAYOUT"),
    .installed_title = word("KEY LAYOUT INSTALLED"),
    .updated_title = word("KEY LAYOUT UPDATED"),
    .refused_title = word("KEY LAYOUT NOT INSTALLED"),
    .install_question = word("Install the key layout {name} {version}?"),
    .reinstall_question = install_again,
    .installed_text =
        word("{name} is installed. Choose Use in the Library's Keys tab to play with it."),
    .problems_heading = word("This layout has problems:"),
    .kept = &kept_aside,
    .refusals = key_layout_refusals,
};

const KindWords graphics{
    .installing_title = word("INSTALLING GRAPHICS PACK"),
    .install_title = word("INSTALL GRAPHICS PACK"),
    .update_title = word("UPDATE GRAPHICS PACK"),
    .reinstall_title = word("REINSTALL GRAPHICS PACK"),
    .replace_title = word("REPLACE GRAPHICS PACK"),
    .installed_title = word("GRAPHICS PACK INSTALLED"),
    .updated_title = word("GRAPHICS PACK UPDATED"),
    .refused_title = word("GRAPHICS PACK NOT INSTALLED"),
    .install_question = word("Install the graphics pack {name} {version}?"),
    .reinstall_question = install_again,
    .installed_text = word(
        "{name} is installed. It changes how units are drawn. It does not change the "
        "game."
    ),
    .problems_heading = word("This pack has problems:"),
    .kept = &kept_aside,
    .refusals = graphics_refusals,
};

const KindWords shader{
    .installing_title = word("INSTALLING SHADER"),
    .install_title = word("INSTALL SHADER"),
    .update_title = word("UPDATE SHADER"),
    .reinstall_title = word("REINSTALL SHADER"),
    .replace_title = word("REPLACE SHADER"),
    .installed_title = word("SHADER INSTALLED"),
    .updated_title = word("SHADER UPDATED"),
    .refused_title = word("SHADER NOT INSTALLED"),
    .install_question = word("Install the shader {name} {version}?"),
    .reinstall_question =
        word("{title} {version} is already installed. Install its files again from {file}?"),
    .installed_text = word("{name} is installed."),
    .problems_heading = word("This pack has problems:"),
    .kept = &kept_aside,
    .refusals = shader_refusals,
    .rest = &graphics,
    .hides_revisions = true,
};

} // namespace oa::app::package_install::kind_words
