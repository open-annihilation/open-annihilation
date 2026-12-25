// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The first-run steps: their layout, their keys and pointer, and their drawing.
// Words are looked up as the screen is laid out. On the language step a built-in
// or installed language in the middle is read from the same catalogue, and the
// language the game shows stays as it was until the player chooses.

#include "oa/ui/first_run/first_run.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/game_files.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/question_input.hpp"
#include "oa/ui/kit/text.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::ui::first_run {

void draw_sample(
    const kit::Canvas& canvas, const kit::Rect& inset, const Model& model, kit::SizeClass size_class
);

namespace {

using oa::data::languages::interface_text;

/// The room inside the setup chrome, from the window's top left.
struct Band {
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
};

/// Returns the band the step's own words share, under the header and above the footer.
///
/// @param width the window's width, in points
/// @param height the window's height, in points
/// @return the band
Band content_band(int32_t width, int32_t height) noexcept {
    const int32_t left = kit::compact_metrics.edge + kit::compact_metrics.padding;
    const int32_t top = kit::compact_metrics.edge + kit::compact_metrics.header_height + 1 +
                        kit::compact_metrics.padding;
    const int32_t bottom = height - kit::compact_metrics.edge - kit::compact_metrics.footer_height -
                           1 - kit::compact_metrics.padding;
    Band band;
    band.left = left;
    band.top = top;
    band.width = std::max(width - 2 * left, int32_t{0});
    band.height = std::max(bottom - top, int32_t{0});
    return band;
}

/// Looks a word up and keeps a string the look can own.
///
/// A language reads that word from the installed catalogue. Null reads the
/// language the game is showing.
///
/// @param english the catalogue text
/// @param language the language to read it in; null for the one in use
/// @return the words to show
std::string
show(std::string_view english, const oa::data::languages::Language* language = nullptr) {
    if (language != nullptr)
        return std::string(oa::data::languages::interface_text_in(english, *language));
    return std::string(interface_text(english));
}

/// One {place} of a pattern and the words it stands for.
struct Place {
    std::string_view name{};
    std::string value{};
};

/// Looks a pattern up and fills each of its {places} once.
///
/// @param english the catalogue text
/// @param places the places it names
/// @return the words to show
std::string filled(std::string_view english, std::initializer_list<Place> places) {
    std::string text = show(english);
    for (const Place& place : places) {
        const std::string token = "{" + std::string(place.name) + "}";
        const auto at = text.find(token);
        if (at != std::string::npos)
            text.replace(at, token.size(), place.value);
    }
    return text;
}

/// The language the language step's own words show in: the card in the middle
/// when the game can read it now. A pack that is not installed yet, and any
/// other step, leave the words in the language in use.
///
/// @param session the session
/// @return the language; null to keep the language in use
const oa::data::languages::Language* centred_language(const Session& session) noexcept {
    if (session.model.step != Step::language || session.carousel.selected < 0)
        return nullptr;
    const auto index = static_cast<std::size_t>(session.carousel.selected);
    if (index >= session.model.cards.size())
        return nullptr;
    const Card& card = session.model.cards[index];
    if (card.kind != CardKind::built_in && card.kind != CardKind::installed)
        return nullptr;
    const oa::data::languages::Language* centred = oa::data::languages::find_by_tag(card.tag);
    if (centred == nullptr || !oa::data::languages::playable(*centred))
        return nullptr;
    return centred;
}

/// Adds one line of text.
///
/// @param[in,out] list the display list
/// @param rect the line
/// @param text the words
/// @param font which font
/// @param ink the colour
void add_text(
    kit::DisplayList& list,
    const kit::Rect& rect,
    std::string text,
    kit::FontRole font,
    kit::Colour ink,
    kit::Align align = kit::Align::left
) {
    if (rect.width <= 0 || rect.height <= 0 || text.empty())
        return;
    kit::Item item;
    item.role = kit::Role::text;
    item.rect = rect;
    item.text = std::move(text);
    item.font = font;
    item.colour = ink;
    item.align = align;
    list.items.push_back(std::move(item));
}

/// Measures a line. A font that reports nothing falls back to the estimate,
/// so a paragraph still wraps when the game font has no glyphs.
///
/// @param fonts the fonts; null estimates
/// @param font which font
/// @return the measure
kit::Measure measure_of(const kit::Fonts* fonts, kit::FontRole font) {
    return [fonts, font](std::string_view words) {
        if (fonts == nullptr || words.empty())
            return kit::estimated_width(words);
        const int32_t measured = kit::text_width(*fonts, font, words);
        if (measured <= 0)
            return kit::estimated_width(words);
        return measured;
    };
}

/// The room a line of the regular font needs so that its letters, as they are
/// drawn, are inside it. The estimate made without fonts is for lighter
/// letters than these, and a measure can be a part of a point short.
///
/// @param fonts the fonts; null estimates
/// @param words the line
/// @return the width, in points
int32_t room_for(const kit::Fonts* fonts, std::string_view words) {
    const int32_t measured = measure_of(fonts, kit::FontRole::regular)(words);
    return measured + (fonts == nullptr ? measured / 8 : 0) + (words.empty() ? 0 : 2);
}

/// Breaks a paragraph into lines and adds them. Returns the row under the last line.
///
/// @param[in,out] list the display list
/// @param fonts the fonts; null estimates
/// @param left the lines' left
/// @param top the first line's top
/// @param width the room
/// @param text the paragraph
/// @param font which font
/// @param ink the colour
/// @return the row under the last line
int32_t add_paragraph(
    kit::DisplayList& list,
    const kit::Fonts* fonts,
    int32_t left,
    int32_t top,
    int32_t width,
    std::string_view text,
    kit::FontRole font,
    kit::Colour ink,
    kit::Align align = kit::Align::left
) {
    const kit::Measure measure = measure_of(fonts, font);
    std::vector<std::string> lines = kit::wrap(text, std::max(width, int32_t{1}), measure);
    if (lines.empty() && !text.empty())
        lines.emplace_back(text);
    const int32_t line_height = font == kit::FontRole::small ? kit::compact_metrics.small_line
                                                             : kit::compact_metrics.regular_line;
    int32_t row = top;
    for (std::string& line : lines) {
        add_text(list, {left, row, width, line_height}, std::move(line), font, ink, align);
        row += line_height;
    }
    return row;
}

/// How tall a wrapped paragraph is.
///
/// @param fonts the fonts; null estimates
/// @param width the room
/// @param text the paragraph
/// @param font which font
/// @return the height, in points
int32_t paragraph_height(
    const kit::Fonts* fonts, int32_t width, std::string_view text, kit::FontRole font
) {
    const kit::Measure measure = measure_of(fonts, font);
    const std::vector<std::string> lines = kit::wrap(text, std::max(width, int32_t{1}), measure);
    const int32_t count = std::max(static_cast<int32_t>(lines.size()), int32_t{1});
    const int32_t line_height = font == kit::FontRole::small ? kit::compact_metrics.small_line
                                                             : kit::compact_metrics.regular_line;
    return count * line_height;
}

/// The height of the band a step's title is centred in.
constexpr int32_t kTitleHeight = 40;
/// The rows between the title's band and the line under it.
constexpr int32_t kTitleGap = 4;

/// Lays a step's title and the line under it out the same way on every
/// step: the title across the band in its prominent size, and the line in
/// the small font, centred under it, wrapped where the band is narrow.
///
/// @param[in,out] scene the scene
/// @param fonts the fonts; null estimates
/// @param band the room under the header
/// @param title the title
/// @param line the words under it
/// @return the row under the line
int32_t add_title(
    Scene& scene,
    const kit::Fonts* fonts,
    const Band& band,
    std::string title,
    std::string_view line
) {
    scene.title_text = std::move(title);
    scene.title = {band.left, band.top, band.width, kTitleHeight};
    return add_paragraph(
        scene.list,
        fonts,
        band.left,
        band.top + kTitleHeight + kTitleGap,
        band.width,
        line,
        kit::FontRole::small,
        kit::colour::hint,
        kit::Align::centre
    );
}

/// Adds a button the chrome does not draw, and remembers it for Tab.
///
/// @param[in,out] list the display list
/// @param[in,out] order Tab's order
/// @param rect the button
/// @param id its number
/// @param name its automation name
/// @param caption its words
/// @param enabled false while a press does not reach it
/// @param style which look
void add_button(
    kit::DisplayList& list,
    std::vector<kit::ControlId>& order,
    const kit::Rect& rect,
    kit::ControlId id,
    std::string name,
    std::string caption,
    bool enabled,
    kit::ButtonStyle style
) {
    kit::ButtonLook look;
    look.caption = caption;
    look.style = style;
    look.enabled = enabled;
    kit::Item item;
    item.role = kit::Role::button;
    item.rect = rect;
    item.text = caption;
    item.look = look;
    list.items.push_back(std::move(item));
    kit::Control control;
    control.id = id;
    control.rect = rect;
    control.enabled = enabled;
    control.name = std::move(name);
    control.kind = kit::ControlKind::button;
    control.focusable = true;
    control.text = std::move(caption);
    list.controls.push_back(std::move(control));
    order.push_back(id);
}

/// The step's word in an automation name.
///
/// @param step the step
/// @return language, online or buttons
std::string_view step_word(Step step) noexcept {
    return step_token(step);
}

/// An automation name, first-run.<step>.<control>.
///
/// @param step the step
/// @param control the control's word
/// @return the name
std::string control_name(Step step, std::string_view control) {
    std::string name = "first-run.";
    name += step_word(step);
    name += '.';
    name += control;
    return name;
}

/// A tag as an automation word: lower case, and anything else a hyphen.
///
/// @param tag the language's tag
/// @return the word
std::string tag_word(std::string_view tag) {
    std::string word;
    word.reserve(tag.size());
    for (const char letter : tag) {
        const auto unit = static_cast<unsigned char>(letter);
        if (unit >= 'A' && unit <= 'Z')
            word.push_back(static_cast<char>(unit - 'A' + 'a'));
        else if ((unit >= 'a' && unit <= 'z') || (unit >= '0' && unit <= '9'))
            word.push_back(static_cast<char>(unit));
        else
            word.push_back('-');
    }
    if (word.empty())
        word = "pack";
    return word;
}

/// The badge's letters: the tag's first two, in capitals. The two ways Chinese
/// is written share their first two, so each has the letters it is known by.
///
/// @param tag the language's tag
/// @return one or two letters
std::string badge_letters(std::string_view tag) {
    const std::string word = tag_word(tag);
    if (word.starts_with("zh-hans"))
        return "SC";
    if (word.starts_with("zh-hant"))
        return "TC";
    std::string letters;
    for (const char letter : word) {
        if (letter >= 'a' && letter <= 'z')
            letters.push_back(static_cast<char>(letter - 'a' + 'A'));
        if (letters.size() == 2)
            break;
    }
    return letters;
}

/// The pill's colours.
///
/// @param card the card
/// @param active the card is the chosen one, and the step speaks its language
/// @return the availability
kit::LanguageAvailability availability_of(const Card& card, bool active) noexcept {
    if (active)
        return kit::LanguageAvailability::active;
    if (card.kind != CardKind::pack)
        return kit::LanguageAvailability::built_in;
    switch (card.pack) {
    case PackState::downloading:
        return kit::LanguageAvailability::downloading;
    case PackState::checking:
        return kit::LanguageAvailability::checking;
    case PackState::failed:
        return kit::LanguageAvailability::failed;
    case PackState::offline:
        return kit::LanguageAvailability::offline;
    case PackState::ready:
        return kit::LanguageAvailability::get;
    }
    return kit::LanguageAvailability::get;
}

/// The pill's words.
///
/// @param card the card
/// @param active the card is the chosen one, and the step speaks its language
/// @param language the language the step is speaking; null for the one in use
/// @return the words
std::string
pill_text(const Card& card, bool active, const oa::data::languages::Language* language) {
    if (active)
        return show("Active", language);
    if (card.kind == CardKind::built_in)
        return show("Built in", language);
    if (card.kind == CardKind::installed)
        return show("Installed", language);
    switch (card.pack) {
    case PackState::downloading:
        return show("Downloading", language);
    case PackState::checking:
        return show("Checking…", language);
    case PackState::failed:
        return show("Couldn't download", language);
    case PackState::offline:
        return show("Offline", language);
    case PackState::ready:
        break;
    }
    std::string pill = show("Get", language);
    if (!card.size_text.empty()) {
        pill += " · ";
        pill += card.size_text;
    }
    return pill;
}

/// The line under a card's names: a download's progress, or why it failed.
///
/// @param card the card
/// @param language the language the step is speaking; null for the one in use
/// @return the line; empty when the card has none
std::string facts_text(const Card& card, const oa::data::languages::Language* language) {
    if (card.kind == CardKind::pack && card.pack == PackState::downloading) {
        std::string line = show("Downloading", language);
        line += ' ';
        line += card.own_name;
        line += " · ";
        line += card.progress_done_text;
        line += ' ';
        line += show("of", language);
        line += ' ';
        line += card.progress_size_text;
        return line;
    }
    if (card.kind == CardKind::pack && card.pack == PackState::failed)
        return card.failure;
    return {};
}

/// The left footer button's word.
///
/// @param leave what the button does
/// @return the catalogue text
std::string_view leave_word(Leave leave) noexcept {
    switch (leave) {
    case Leave::quit:
        return "Quit";
    case Leave::cancel:
        return "Cancel";
    case Leave::skip:
        break;
    }
    return "Skip";
}

/// What the left footer button asks for.
///
/// @param leave what the button does
/// @return skip for Skip; quit for Quit and Cancel, which leave the games as they are
Ask leave_ask(Leave leave) noexcept {
    return leave == Leave::skip ? Ask::skip : Ask::quit;
}

/// Counts the ticked games that are to be copied.
///
/// @param model the model
/// @return how many; the copying step follows the game step when there is one
std::size_t copied_games(const Model& model) noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(model.games, [](const GameOffer& offer) {
        return offer.offered && offer.how == How::copy;
    }));
}

/// Tells whether the game step lists the places a game can be copied from.
///
/// @param offer the game
/// @return true when its places show, and the button that asks for one
bool lists_places(const GameOffer& offer) noexcept {
    return offer.offered && offer.how == How::copy;
}

/// The place a source row stands for.
struct PlaceSpot {
    std::size_t game{}; ///< the game, by its index in the model
    int32_t index{-1};  ///< the place in that game's list; -1 when there is none
};

/// Finds the place a source row stands for.
///
/// @param model the model
/// @param row the row, counted over every game that lists its places
/// @return the game and its place; an index of -1 when there is no such row
PlaceSpot place_at(const Model& model, int32_t row) noexcept {
    if (row < 0)
        return {};
    for (std::size_t game = 0; game < model.games.size(); ++game) {
        const GameOffer& offer = model.games[game];
        if (!lists_places(offer))
            continue;
        const auto count = static_cast<int32_t>(offer.sources.size());
        if (row < count)
            return {game, row};
        row -= count;
    }
    return {};
}

/// Finds a game's first source row.
///
/// @param model the model
/// @param game the game, by its index in the model
/// @return the row, counted over every game that lists its places
int32_t first_row(const Model& model, std::size_t game) noexcept {
    int32_t row = 0;
    for (std::size_t at = 0; at < game && at < model.games.size(); ++at) {
        if (lists_places(model.games[at]))
            row += static_cast<int32_t>(model.games[at].sources.size());
    }
    return row;
}

/// Finds the source row the step has chosen: the first game's that has one.
///
/// @param model the model
/// @return the row, counted over every game that lists its places; -1 for none
int32_t chosen_row(const Model& model) noexcept {
    for (std::size_t game = 0; game < model.games.size(); ++game) {
        const GameOffer& offer = model.games[game];
        if (lists_places(offer) && offer.source >= 0 &&
            offer.source < static_cast<int32_t>(offer.sources.size()))
            return first_row(model, game) + offer.source;
    }
    return -1;
}

/// The page word beside the title: Setup from the first step of a setup to
/// its last, Welcome on a walk that sets no game up.
///
/// @param session the session
/// @param language the language the language step is speaking; null otherwise
/// @return the word
std::string page_word(const Session& session, const oa::data::languages::Language* language) {
    const Walk walk = session.model.walk;
    const bool sets_up = walk == Walk::setup || walk == Walk::install || walk == Walk::located;
    return show(sets_up ? "Setup" : "Welcome", language);
}

/// The words of the button that asks for a place to copy a game from.
///
/// @param offer the game
/// @return the words, in the language in use
std::string place_caption(const GameOffer& offer) {
    return show(offer.sources.empty() ? "Choose where to copy from…" : "Add another…");
}

/// What one ticked game still needs before Next can be pressed.
///
/// @param offer the game, which is not ready
/// @param arriving a demo is arriving, this game's or one before it
/// @return the line, in the language in use
std::string missing_for(const GameOffer& offer, bool arriving) {
    switch (offer.how) {
    case How::copy:
        return filled(
            "Press {button} to find {game}.",
            {{"button", place_caption(offer)}, {"game", offer.name}}
        );
    case How::demo:
        if (arriving)
            return filled("Wait for the demo of {game} to download.", {{"game", offer.name}});
        return filled("Press Play the demo to get the demo of {game}.", {{"game", offer.name}});
    case How::locate:
    case How::not_now:
        break;
    }
    return filled("Press Locate… to find {game}.", {{"game", offer.name}});
}

/// Says why Next takes no press on the step on screen, and what to do.
///
/// @param model the model
/// @param language the language the language step is speaking; null on the other steps
/// @return the line; empty while Next can be pressed
std::string next_missing(const Model& model, const oa::data::languages::Language* language) {
    if (model.step == Step::language)
        return download_busy(model)
                   ? show("Wait for the language to download, or cancel it.", language)
                   : std::string{};
    if (model.step == Step::game) {
        if (games_ready(model))
            return {};
        const bool arriving = std::ranges::any_of(model.games, &GameOffer::demo_downloading);
        for (const GameOffer& offer : model.games) {
            if (offer.offered && offer.ticked && !offer_ready(offer))
                return missing_for(offer, arriving);
        }
        return show("Tick a game to go on.");
    }
    const CopyView& copy = model.copy;
    if (model.step == Step::copying && !copy.checked && !copy_failed(copy) &&
        copy.changed.empty() && (copy.hashing || (!copy.running && !copy.paused)))
        return show(copy.hashing ? "Wait for the check of the copy." : "The copy is starting.");
    return {};
}

/// Fills the setup chrome's look for a step.
///
/// @param session the session
/// @param width the window's width
/// @param height the window's height
/// @param back_enabled Back takes a press
/// @param next_enabled Next takes a press
/// @param language the language the language step is speaking; null on the other steps
/// @return the look
kit::SetupChromeLook chrome_look(
    const Session& session,
    int32_t width,
    int32_t height,
    bool back_enabled,
    bool next_enabled,
    const oa::data::languages::Language* language
) {
    kit::SetupChromeLook look;
    look.width = width;
    look.height = height;
    look.page = page_word(session, language);
    // In a window the title bar already names the game.
    look.brand = !session.model.windowed;
    const StepPlace place = step_place(session.model.step, session.model.walk);
    const bool several = session.model.step == Step::game && offered_games(session.model) > 1;
    look.step_name = show(several ? "THE GAMES" : place.name, language);
    look.step_pattern = language != nullptr ? show(kit::step_line_pattern, language)
                                            : std::string(interface_text(kit::step_line_pattern));
    look.step_index = place.index;
    look.step_count = place.count;
    // One word for the whole walk. The host chooses it. Copying does not
    // swap in Cancel: Escape still returns to the game step.
    look.skip = show(leave_word(session.model.leave), language);
    look.back = show("Back", language);
    look.next = show("Next", language);
    look.skip_enabled = true;
    look.back_enabled = back_enabled;
    look.next_enabled = next_enabled;
    const Step step = session.model.step;
    if (step == Step::game) {
        // An install has no step before this one.
        look.back_enabled = step_before(step, session.model.walk).has_value();
        const std::size_t copied = copied_games(session.model);
        look.next = show(
            copied == 0   ? "Next"
            : copied == 1 ? "Copy the game"
                          : "Copy the games",
            language
        );
        look.next_enabled = games_ready(session.model);
        // The accent's look does not say that a button takes no press.
        if (!look.next_enabled)
            look.next_style = kit::ButtonStyle::plain;
    } else if (step == Step::copying) {
        look.back_enabled = false;
        if (copy_failed(session.model.copy)) {
            look.next = show("Choose another place", language);
            look.next_style = kit::ButtonStyle::accent;
            look.next_enabled = true;
        } else if (
            session.model.copy.checked || (session.model.copy.paused && !session.model.copy.hashing)
        ) {
            look.next = show("Continue", language);
            look.next_style = kit::ButtonStyle::accent;
            if (session.model.copy.checked && session.copy_continue_ms > 0) {
                const int32_t seconds = (session.copy_continue_ms + 999) / 1000;
                look.next += " · ";
                look.next += std::to_string(seconds);
            }
            look.next_enabled = true;
        } else {
            look.next = show("Pause", language);
            look.next_style = kit::ButtonStyle::plain;
            // The check of the copy cannot be paused.
            look.next_enabled = session.model.copy.running && !session.model.copy.hashing;
        }
    }
    return look;
}

/// Adds the line beside Next that says why it takes no press: two short
/// lines at the most, right of the quiet button and up against Back.
///
/// @param[in,out] scene the scene
/// @param buttons the footer's buttons
/// @param line the words; empty adds nothing
/// @param step the step, for the line's automation name
/// @param fonts the fonts; null estimates
void add_missing_line(
    Scene& scene,
    const kit::SetupButtons& buttons,
    std::string line,
    Step step,
    const kit::Fonts* fonts
) {
    if (line.empty())
        return;
    const int32_t gap = kit::compact_metrics.padding;
    const int32_t left = buttons.skip.x + buttons.skip.width + gap;
    const int32_t width = std::max(buttons.back.x - gap - left, int32_t{1});
    const int32_t high = paragraph_height(fonts, width, line, kit::FontRole::small);
    const kit::Rect place{left, buttons.back.y + (buttons.back.height - high) / 2, width, high};
    add_paragraph(
        scene.list,
        fonts,
        place.x,
        place.y,
        place.width,
        line,
        kit::FontRole::small,
        kit::colour::text,
        kit::Align::right
    );
    // Automation and a screen reader read it; no press reaches it.
    kit::Control control;
    control.id = missing_id;
    control.rect = place;
    control.enabled = false;
    control.name = control_name(step, "missing");
    control.kind = kit::ControlKind::area;
    control.focusable = false;
    control.live = 1;
    control.text = std::move(line);
    scene.list.controls.push_back(std::move(control));
}

/// Adds the chrome and its three buttons, and says beside Next why it takes
/// no press while it does not.
///
/// @param[in,out] scene the scene
/// @param[in,out] order Tab's order
/// @param session the session
/// @param width the window's width
/// @param height the window's height
/// @param back_enabled Back takes a press
/// @param next_enabled Next takes a press
/// @param language the language the language step is speaking; null on the other steps
/// @param fonts the fonts; null estimates
void add_chrome(
    Scene& scene,
    std::vector<kit::ControlId>& order,
    const Session& session,
    int32_t width,
    int32_t height,
    bool back_enabled,
    bool next_enabled,
    const oa::data::languages::Language* language,
    const kit::Fonts* fonts
) {
    const kit::SetupChromeLook look =
        chrome_look(session, width, height, back_enabled, next_enabled, language);
    kit::add_setup_chrome(scene.list, {0, 0}, look);
    // Measured in the fonts the chrome is drawn in, so a press and the focus
    // ring are on the button the player sees.
    const kit::SetupButtons buttons = kit::setup_buttons(fonts, look);
    const Step step = session.model.step;
    if (!look.next_enabled)
        add_missing_line(scene, buttons, next_missing(session.model, language), step, fonts);
    kit::add_setup_controls(
        scene.list,
        {0, 0},
        buttons,
        look,
        skip_id,
        control_name(step, "skip"),
        back_id,
        control_name(step, "back"),
        next_id,
        control_name(step, "next")
    );
    order.push_back(skip_id);
    order.push_back(back_id);
    order.push_back(next_id);
}

/// One channel of a rule blended over the window face at half.
///
/// The same mix the painter uses at 128 of 256: the face keeps half, the
/// rule takes half, and a half is added before the divide.
///
/// @param under the window face's channel
/// @param over the rule's channel
/// @return the blended channel
uint8_t floor_channel(uint8_t under, uint8_t over) noexcept {
    constexpr uint32_t kOpaque = 256;
    constexpr uint32_t kShare = kOpaque / 2;
    const uint32_t painted = uint32_t{over} * kShare + kOpaque / 2;
    return static_cast<uint8_t>((uint32_t{under} * (kOpaque - kShare) + painted) / kOpaque);
}

/// The floor's ink: half the strength of a rule, over the window face.
///
/// @return the colour
kit::Colour floor_ink() noexcept {
    return {
        floor_channel(kit::colour::panel.r, kit::colour::rule.r),
        floor_channel(kit::colour::panel.g, kit::colour::rule.g),
        floor_channel(kit::colour::panel.b, kit::colour::rule.b),
    };
}

/// Draws the floor the language cards stand on: a grid, denser toward its top.
///
/// The lines are half a rule over the window face, at every size, so they
/// do not read as the edges of a table under the cards. They end inside the
/// window's own edge, which stays one whole line.
///
/// @param[in,out] list the display list
/// @param width the window's width
/// @param top the grid's top
/// @param bottom the grid's bottom
void add_floor(kit::DisplayList& list, int32_t width, int32_t top, int32_t bottom) {
    constexpr int32_t kEdge = kit::compact_metrics.edge;
    if (width <= 2 * kEdge || bottom - top < 8)
        return;
    const kit::Colour ink = floor_ink();
    constexpr int32_t kRows = 5;
    for (int32_t row = 0; row <= kRows; ++row) {
        const int32_t y = top + (bottom - top) * row * row / (kRows * kRows);
        kit::Item rule;
        rule.role = kit::Role::rule;
        rule.rect = {kEdge, y, width - 2 * kEdge, 1};
        rule.colour = ink;
        list.items.push_back(std::move(rule));
    }
    constexpr int32_t kColumns = 12;
    for (int32_t column = 1; column < kColumns; ++column) {
        const int32_t x = width * column / kColumns;
        kit::Item rule;
        rule.role = kit::Role::rule;
        rule.rect = {x, top, 1, bottom - top};
        rule.colour = ink;
        list.items.push_back(std::move(rule));
    }
}

/// The largest Library window that fits a room, at that window's own class.
struct SampleFit {
    kit::SizeClass size_class{kit::SizeClass::compact};
    int32_t width{};
    int32_t height{};
};

/// Picks a Library window that fits a room so the picture is not stretched.
///
/// @param room_width the room's width
/// @param room_height the room's height
/// @return the window
SampleFit fit_sample(int32_t room_width, int32_t room_height) {
    constexpr int32_t kChrome = 2 + 2 * kit::picture_well_inset;
    const kit::SizeClass order[] = {
        kit::SizeClass::large, kit::SizeClass::regular, kit::SizeClass::compact
    };
    for (const kit::SizeClass size_class : order) {
        const kit::Metrics& metrics = kit::metrics_of(size_class);
        if (metrics.dialog_width + kChrome <= room_width &&
            metrics.dialog_height + kChrome <= room_height)
            return {size_class, metrics.dialog_width, metrics.dialog_height};
    }
    return {
        kit::SizeClass::compact,
        std::max(room_width - kChrome, int32_t{1}),
        std::max(room_height - kChrome, int32_t{1}),
    };
}

/// The card the carousel is on or turning to.
///
/// @param session the session
/// @return its index; -1 when the carousel has no card
int32_t chosen_card(const Session& session) noexcept {
    const int32_t selected = session.carousel.selected;
    if (selected < 0 || static_cast<std::size_t>(selected) >= session.model.cards.size())
        return -1;
    return selected;
}

/// Moves a focus that rests on a language card to the chosen card, so the
/// focus ring marks the card the carousel turns to and no other. A focus on
/// an arrow or a footer button stays where it is.
///
/// @param[in,out] session the session
/// @return true when the focus moved
bool follow_chosen(Session& session) noexcept {
    if (session.model.step != Step::language)
        return false;
    const kit::ControlId focused = session.interaction.focused;
    if (focused < card_id || focused >= source_id)
        return false;
    const int32_t chosen = chosen_card(session);
    if (chosen < 0 || focused == card_id + chosen)
        return false;
    session.interaction.focused = card_id + chosen;
    return true;
}

/// The control the game step opens on: with two games the first one's tick;
/// with one, the place chosen, Next once the game is ready, or the way to set
/// it up.
///
/// @param model the model
/// @return that control
kit::ControlId game_target(const Model& model) noexcept {
    const std::size_t offered = offered_games(model);
    for (std::size_t game = 0; game < model.games.size(); ++game) {
        const GameOffer& offer = model.games[game];
        if (!offer.offered)
            continue;
        if (offered > 1)
            return tick_id + static_cast<int32_t>(game);
        if (const int32_t row = chosen_row(model); row >= 0)
            return source_id + row;
        if (games_ready(model))
            return next_id;
        if (lists_places(offer))
            return another_id(game);
        return way_control(game, offer.ticked ? offer.how : How::locate);
    }
    return next_id;
}

/// The control a step opens on, which Return and Space act on before a key
/// has shown the ring: the choice that is made now, or the button that goes on.
///
/// @param session the session
/// @return that control
kit::ControlId opening_target(const Session& session) noexcept {
    // No card takes a press while a pack is arriving.
    if (session.model.step == Step::language)
        return download_busy(session.model) ? cancel_id : card_id + session.carousel.selected;
    if (session.model.step == Step::game && session.model.check)
        return check_id;
    if (session.model.step == Step::game)
        return game_target(session.model);
    if (session.model.step == Step::online)
        return session.model.online_on ? on_id : off_id;
    if (session.model.step == Step::buttons)
        return start_id;
    // The changed-install question's default is its first button.
    if (session.model.step == Step::copying && !session.model.copy.changed.empty() &&
        !session.model.copy.checked)
        return changed_choose_id;
    return next_id;
}

/// Tells whether the focus is on a choice that is already made: the language
/// in use, or the online choice that is on.
///
/// @param session the session
/// @return true when choosing it again would change nothing
bool on_made_choice(const Session& session) noexcept {
    const kit::ControlId focused = session.interaction.focused;
    if (session.model.step == Step::online)
        return focused == (session.model.online_on ? on_id : off_id);
    const int32_t chosen = chosen_card(session);
    return session.model.step == Step::language && chosen >= 0 && focused == card_id + chosen &&
           session.model.cards[static_cast<std::size_t>(chosen)].current;
}

/// Tells whether a control is on the step and takes a press.
///
/// @param list the step's controls
/// @param id the control
/// @return true when it takes a press
bool takes_press(const kit::DisplayList& list, kit::ControlId id) noexcept {
    const kit::Control* control = kit::control_of(list, id);
    return control != nullptr && control->enabled;
}

/// Takes the stops that take no press out of Tab's order.
///
/// @param[in,out] list the step's controls
void pass_over_disabled(kit::DisplayList& list) {
    std::erase_if(list.tab_order, [&list](kit::ControlId stop) {
        const auto group = std::ranges::find(list.composites, stop, &kit::Composite::id);
        if (group == list.composites.end())
            return !takes_press(list, stop);
        return std::ranges::none_of(group->parts, [&list](kit::ControlId part) {
            return takes_press(list, part);
        });
    });
}

/// Moves the carousel one card, wrapping from either end when it has more than one.
///
/// @param[in,out] model the carousel
/// @param next true moves to the next card, false to the previous
/// @return true when the selection changed
bool step_carousel(kit::CarouselModel& model, bool next) {
    if (model.count <= 1)
        return false;
    // The unwrapped index keeps the direction when two cards make both ways
    // the same length. carousel_go turns that into one step.
    const kit::CarouselCommand command{!next, next, false};
    return kit::carousel_command(model, command) != kit::CarouselEvent::none;
}

/// Lays the language step out.
///
/// @param[in,out] scene the scene
/// @param session the session
/// @param frame the room
/// @param fonts the fonts
void lay_language(
    Scene& scene, const Session& session, const kit::Frame& frame, const kit::Fonts* fonts
) {
    const int32_t width = frame.area.width;
    const int32_t height = frame.area.height;
    const bool busy = download_busy(session.model);
    const oa::data::languages::Language* const preview = centred_language(session);
    std::vector<kit::ControlId> order;
    add_chrome(scene, order, session, width, height, false, !busy, preview, fonts);

    const Band band = content_band(width, height);
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    int32_t row = add_title(
        scene,
        fonts,
        band,
        show("Welcome to Open Annihilation", preview),
        show("Choose your language.", preview)
    );
    row += 8;

    constexpr int32_t kArrow = 28;
    // What the first download makes is said while a language that would be
    // downloaded is chosen. Its room is kept, so nothing moves when it comes.
    std::string note = show("Other languages download from Core Prime.", preview);
    const std::string longer =
        note + " " +
        show("The first download makes a random install ID, which a later step explains.", preview);
    const int32_t note_width = std::max(band.width, int32_t{1});
    const int32_t note_height = std::max(
        paragraph_height(fonts, note_width, note, kit::FontRole::small),
        paragraph_height(fonts, note_width, longer, kit::FontRole::small)
    );
    std::string status;
    bool show_bar = false;
    bool show_action = false;
    bool action_cancel = false;
    if (session.carousel.selected >= 0 &&
        static_cast<std::size_t>(session.carousel.selected) < session.model.cards.size()) {
        const Card& chosen =
            session.model.cards[static_cast<std::size_t>(session.carousel.selected)];
        if (chosen.kind == CardKind::pack)
            note = longer;
        status = facts_text(chosen, preview);
        show_bar = chosen.kind == CardKind::pack && chosen.pack == PackState::downloading &&
                   chosen.progress_whole > 0;
        action_cancel = chosen.kind == CardKind::pack && (chosen.pack == PackState::downloading ||
                                                          chosen.pack == PackState::checking);
        show_action =
            action_cancel || (chosen.kind == CardKind::pack && chosen.pack == PackState::failed);
    }
    std::string hint;
    switch (session.model.catalogue) {
    case CatalogueNote::none:
        break;
    case CatalogueNote::reading:
        hint = show("Reading the list of languages…", preview);
        break;
    case CatalogueNote::unread:
        hint = show("The catalogue could not be read, so language packs stay offline.", preview);
        break;
    case CatalogueNote::downloads_off:
        hint = show("Downloads are off, so language packs stay offline.", preview);
        break;
    }
    int32_t under = 8 + note_height;
    if (!status.empty())
        under += kit::compact_metrics.small_line + 4;
    if (show_bar)
        under += metrics.progress_bar_height + 4;
    if (show_action)
        under += kit::compact_metrics.button_height + 4;
    if (!hint.empty())
        under += 4 + paragraph_height(fonts, note_width, hint, kit::FontRole::small);
    const int32_t footer_limit = height - kit::compact_metrics.edge -
                                 kit::compact_metrics.footer_height - 1 -
                                 kit::compact_metrics.padding;
    kit::CarouselGeometry geometry = kit::carousel_fit(width, metrics);
    constexpr int32_t kFloor = 48;
    constexpr int32_t kLeastFloor = 12;
    // The cards take the room between the title and the lines under them: a
    // low window gives up the floor round them first, then their size, so
    // the note ends above the footer.
    const int32_t card_room = footer_limit - under - kit::carousel_pager_band - row;
    if (geometry.card_height + kLeastFloor > card_room) {
        const int32_t high = std::max(card_room - kLeastFloor, int32_t{1});
        geometry.card_width = std::max(geometry.card_width * high / geometry.card_height, 1);
        geometry.step = std::max(geometry.step * high / geometry.card_height, 1);
        geometry.card_height = high;
    }
    const int32_t band_height =
        std::min(geometry.card_height + kFloor, std::max(card_room, geometry.card_height));
    const int32_t carousel_height = band_height + kit::carousel_pager_band;
    int32_t band_y = height / 2 - band_height / 2;
    if (band_y < row)
        band_y = row;
    if (band_y + carousel_height + under > footer_limit)
        band_y = std::max(row, footer_limit - under - carousel_height);
    scene.carousel = {0, band_y, width, carousel_height};
    const int32_t arrow_y = band_y + band_height / 2 - kArrow / 2;
    scene.previous = {4, arrow_y, kArrow, kArrow};
    scene.next_arrow = {width - 4 - kArrow, arrow_y, kArrow, kArrow};
    add_floor(scene.list, width, band_y + band_height / 2, band_y + band_height);

    kit::CarouselLook carousel;
    carousel.card_width = geometry.card_width;
    carousel.card_height = geometry.card_height;
    carousel.step = geometry.step;
    carousel.centre_milli = kit::carousel_index_milli(session.carousel);
    carousel.reduced_motion = frame.reduced_motion;
    carousel.wrap = session.model.cards.size() > 1;
    carousel.side_names_only = frame.size_class == kit::SizeClass::compact;
    carousel.far_pills = true;
    // The chosen card alone is marked: the ring once it faces the player,
    // and the Active look while the step speaks its language, which is the
    // language in use or a built-in or installed language in the middle.
    // The language in use loses that look while another card is chosen.
    const int32_t chosen_index = chosen_card(session);
    carousel.chosen = chosen_index;
    const bool chosen_speaks =
        chosen_index >= 0 &&
        (session.model.cards[static_cast<std::size_t>(chosen_index)].current || preview != nullptr);
    carousel.cards.reserve(session.model.cards.size());
    for (std::size_t at = 0; at < session.model.cards.size(); ++at) {
        const Card& card = session.model.cards[at];
        const bool active = chosen_speaks && static_cast<int32_t>(at) == chosen_index;
        kit::CarouselCard face;
        face.letters = badge_letters(card.tag);
        face.own_name = card.own_name;
        if (card.english_name != card.own_name)
            face.english_name = card.english_name;
        face.facts = facts_text(card, preview);
        face.pill = pill_text(card, active, preview);
        face.availability = availability_of(card, active);
        face.disabled =
            busy && card.pack != PackState::downloading && card.pack != PackState::checking;
        carousel.cards.push_back(std::move(face));
    }
    kit::add_carousel(scene.list, scene.carousel, carousel);

    const kit::Rect places_band = kit::carousel_band(scene.carousel);
    scene.places = kit::carousel_places(
        places_band,
        geometry,
        static_cast<int32_t>(session.model.cards.size()),
        carousel.centre_milli,
        frame.reduced_motion,
        carousel.wrap
    );
    std::vector<kit::CarouselSlot> left_to_right = scene.places;
    std::sort(
        left_to_right.begin(),
        left_to_right.end(),
        [](const kit::CarouselSlot& left, const kit::CarouselSlot& right) {
            return left.face.x < right.face.x;
        }
    );
    const bool wraps = session.carousel.count > 1;
    const bool has_previous = wraps;
    const bool has_next = wraps;
    kit::add_carousel_control(
        scene.list,
        scene.previous,
        previous_id,
        control_name(Step::language, "previous"),
        show("Previous", preview),
        has_previous
    );
    order.push_back(previous_id);
    std::vector<kit::ControlId> cards;
    for (const kit::CarouselSlot& slot : left_to_right) {
        if (slot.index < 0 || static_cast<std::size_t>(slot.index) >= session.model.cards.size())
            continue;
        const Card& card = session.model.cards[static_cast<std::size_t>(slot.index)];
        const bool enabled = !busy;
        const kit::ControlId id = card_id + slot.index;
        kit::add_carousel_control(
            scene.list,
            slot.face,
            id,
            control_name(Step::language, "card." + tag_word(card.tag)),
            card.own_name,
            enabled
        );
        cards.push_back(id);
    }
    // The cards are one grid. Tab leaves it, so a press on Tab no longer
    // lands on the next card and gets pulled back to the centred one.
    if (!cards.empty()) {
        kit::Composite group;
        group.id = language_cards_id;
        group.axis = kit::CompositeAxis::grid;
        group.columns = static_cast<int32_t>(cards.size());
        group.role = kit::CompositeRole::list;
        group.name = control_name(Step::language, "cards");
        group.parts = cards;
        const kit::ControlId focused = session.interaction.focused;
        const int32_t chosen = chosen_card(session);
        const kit::ControlId chosen_id = chosen >= 0 ? card_id + chosen : kit::no_control;
        const bool focused_card = std::find(cards.begin(), cards.end(), focused) != cards.end();
        const bool chosen_shown = std::find(cards.begin(), cards.end(), chosen_id) != cards.end();
        if (focused_card)
            group.current = focused;
        else if (chosen_shown)
            group.current = chosen_id;
        else
            group.current = cards.front();
        scene.list.composites.push_back(std::move(group));
        order.push_back(language_cards_id);
    }
    kit::add_carousel_control(
        scene.list,
        scene.next_arrow,
        next_card_id,
        control_name(Step::language, "next-card"),
        show("Next", preview),
        has_next
    );
    order.push_back(next_card_id);

    int32_t row_under = scene.carousel.y + scene.carousel.height + 8;
    if (!status.empty()) {
        add_text(
            scene.list,
            {band.left, row_under, band.width, kit::compact_metrics.small_line},
            status,
            kit::FontRole::small,
            kit::colour::text,
            kit::Align::centre
        );
        row_under += kit::compact_metrics.small_line + 4;
    }
    if (show_bar && session.carousel.selected >= 0 &&
        static_cast<std::size_t>(session.carousel.selected) < session.model.cards.size()) {
        const Card& chosen =
            session.model.cards[static_cast<std::size_t>(session.carousel.selected)];
        const int32_t bar_width = std::min(geometry.card_width, band.width);
        const kit::Rect bar{
            band.left + std::max((band.width - bar_width) / 2, int32_t{0}),
            row_under,
            bar_width,
            metrics.progress_bar_height
        };
        kit::Item progress;
        progress.role = kit::Role::progress;
        progress.rect = bar;
        progress.look = kit::ProgressLook{chosen.progress_done, chosen.progress_whole};
        scene.list.items.push_back(std::move(progress));
        row_under += metrics.progress_bar_height + 4;
    }
    if (show_action) {
        const std::string caption =
            action_cancel ? show("Cancel download", preview) : show("Retry", preview);
        const int32_t button_width = std::max(kit::compact_metrics.button_width, int32_t{120});
        const int32_t used = std::min(button_width, band.width);
        const kit::Rect button{
            band.left + std::max((band.width - used) / 2, int32_t{0}),
            row_under,
            used,
            kit::compact_metrics.button_height
        };
        add_button(
            scene.list,
            order,
            button,
            action_cancel ? cancel_id : retry_id,
            control_name(Step::language, action_cancel ? "cancel" : "retry"),
            caption,
            true,
            action_cancel ? kit::ButtonStyle::plain : kit::ButtonStyle::accent
        );
        row_under += kit::compact_metrics.button_height + 4;
    }
    std::ignore = add_paragraph(
        scene.list,
        fonts,
        band.left,
        row_under,
        band.width,
        note,
        kit::FontRole::small,
        kit::colour::hint,
        kit::Align::centre
    );
    if (!hint.empty()) {
        add_paragraph(
            scene.list,
            fonts,
            band.left,
            row_under + note_height + 4,
            band.width,
            hint,
            kit::FontRole::small,
            kit::colour::quiet,
            kit::Align::centre
        );
    }
    scene.list.tab_order = std::move(order);
}

/// Lays the online-features step out.
///
/// @param[in,out] scene the scene
/// @param session the session
/// @param frame the room
/// @param fonts the fonts
void lay_online(
    Scene& scene, const Session& session, const kit::Frame& frame, const kit::Fonts* fonts
) {
    const int32_t width = frame.area.width;
    const int32_t height = frame.area.height;
    std::vector<kit::ControlId> order;
    // A setup without a copy goes on at this step, so it has no Back there.
    const bool back_enabled = step_before(Step::online, session.model.walk).has_value();
    add_chrome(scene, order, session, width, height, back_enabled, true, nullptr, fonts);
    const Band band = content_band(width, height);

    const std::string heading = show("Downloads and updates");
    const std::string feature_packs =
        show("Get language packs, mods and map packs from Core Prime.");
    const std::string feature_lists =
        show("OA checks for updates when it starts and when the Library opens.");
    const std::string panel_body = show(
        "A random number, made when you first download something. Each site you download from gets "
        "its own, and only when you download from it. Turn it off in Settings and OA forgets it, "
        "and downloads from that site stop."
    );
    const std::string on_title = show("Turn on online features");
    const std::string on_hint =
        show("OA checks for updates by itself, and you can download from Core Prime.");
    const std::string off_title = show("Not now");
    const std::string off_hint = show(
        "OA does not check for updates, and downloads from Core Prime are off. You can turn them "
        "on in Settings."
    );
    const int32_t card_height = kit::choice_card_height();
    constexpr int32_t kGap = 16;
    constexpr int32_t kChrome = 2 + 2 * kit::picture_well_inset;
    constexpr int32_t kTextFloor = 360;
    const auto column_height = [&](int32_t column) {
        const int32_t room = std::max(column, int32_t{1});
        const int32_t heading_h = paragraph_height(fonts, room, heading, kit::FontRole::regular);
        const int32_t packs_h = paragraph_height(fonts, room, feature_packs, kit::FontRole::small);
        const int32_t lists_h = paragraph_height(fonts, room, feature_lists, kit::FontRole::small);
        const int32_t body_h = paragraph_height(
            fonts, std::max(column - 16, int32_t{1}), panel_body, kit::FontRole::small
        );
        const int32_t panel_h = 8 + kit::compact_metrics.regular_line + 4 + body_h + 8;
        // The card's own height holds one hint line. A wrapped hint grows it.
        const auto hint_extra = [&](std::string_view hint) {
            const int32_t hint_room = std::max(column - 30, int32_t{1});
            const int32_t tall = paragraph_height(fonts, hint_room, hint, kit::FontRole::small);
            return std::max(tall - kit::compact_metrics.small_line, int32_t{0});
        };
        return kit::compact_metrics.small_line + 4 + heading_h + 6 + packs_h + 2 + lists_h + 2 + 6 +
               panel_h + 8 + card_height * 2 + hint_extra(on_hint) + hint_extra(off_hint) + 8;
    };
    const auto place_well = [&](const kit::Rect& well_rect, const SampleFit& fitted) {
        kit::PictureWellLook well;
        well.stand_in = fonts == nullptr;
        kit::add_picture_well(scene.list, well_rect, well);
        const kit::PictureWellLayout placed = kit::picture_well_layout(well_rect, false);
        scene.well_inset = placed.inset;
        scene.sample_class = fitted.size_class;
        scene.sample = fonts != nullptr && placed.inset.width > 8 && placed.inset.height > 8;
    };

    // What the step holds stands in the middle of the band, as much room
    // above it as below.
    const auto centred_top = [&band](int32_t tall) {
        return band.top + std::max((band.height - tall) / 2, int32_t{0});
    };
    bool beside = false;
    SampleFit fitted{};
    int32_t text_left = band.left;
    int32_t text_top = band.top;
    int32_t text_width = band.width;
    // At Compact the well is a strip of the sample's header. The text takes
    // that room, from the top of the band. Regular and Large keep the well.
    const bool show_well = frame.size_class != kit::SizeClass::compact;
    if (show_well && band.width >= kTextFloor + kGap + 200 && band.height >= 200) {
        const int32_t well_room = band.width - kTextFloor - kGap;
        fitted = fit_sample(well_room, band.height);
        const kit::Metrics& fitted_metrics = kit::metrics_of(fitted.size_class);
        const bool real_dialog = fitted.width == fitted_metrics.dialog_width &&
                                 fitted.height == fitted_metrics.dialog_height;
        const int32_t well_w = fitted.width + kChrome;
        const int32_t well_h = fitted.height + kChrome;
        const int32_t column = band.width - well_w - kGap;
        if (real_dialog && column >= 280 && well_h <= band.height &&
            column_height(column) <= band.height) {
            beside = true;
            text_top = centred_top(std::max(well_h, column_height(column)));
            place_well({band.left, text_top, well_w, well_h}, fitted);
            text_left = band.left + well_w + kGap;
            text_width = std::max(band.left + band.width - text_left, int32_t{1});
        }
    }
    if (show_well && !beside) {
        const int32_t words = column_height(std::max(band.width, int32_t{1}));
        int32_t room_h = std::max(band.height - words - 8, int32_t{72});
        const int32_t cap = std::max(band.height * 2 / 5, int32_t{72});
        if (room_h > cap)
            room_h = cap;
        fitted = fit_sample(band.width, room_h);
        const int32_t well_w = std::min(fitted.width + kChrome, std::max(band.width, int32_t{1}));
        const int32_t well_h = std::min(fitted.height + kChrome, std::max(room_h, int32_t{72}));
        const kit::Rect well_rect{
            band.left + std::max((band.width - well_w) / 2, int32_t{0}),
            centred_top(well_h + 8 + words),
            well_w,
            well_h
        };
        place_well(well_rect, fitted);
        text_top = well_rect.y + well_rect.height + 8;
        text_width = std::max(band.width, int32_t{1});
    }
    if (!show_well)
        text_top = centred_top(column_height(text_width));

    int32_t row = text_top;
    add_text(
        scene.list,
        {text_left, row, text_width, kit::compact_metrics.small_line},
        show("ONLINE FEATURES"),
        kit::FontRole::small,
        kit::colour::quiet
    );
    row += kit::compact_metrics.small_line + 4;
    row = add_paragraph(
        scene.list,
        fonts,
        text_left,
        row,
        text_width,
        heading,
        kit::FontRole::regular,
        kit::colour::text
    );
    row += 6;
    const std::string features_text[] = {feature_packs, feature_lists};
    for (const std::string& line : features_text) {
        row = add_paragraph(
            scene.list,
            fonts,
            text_left,
            row,
            text_width,
            line,
            kit::FontRole::small,
            kit::colour::text
        );
        row += 2;
    }
    row += 6;

    const int32_t panel_body_height = paragraph_height(
        fonts, std::max(text_width - 16, int32_t{1}), panel_body, kit::FontRole::small
    );
    const int32_t panel_height = 8 + kit::compact_metrics.regular_line + 4 + panel_body_height + 8;
    const kit::Rect panel{text_left, row, text_width, panel_height};
    kit::Item ground;
    ground.role = kit::Role::fill;
    ground.rect = panel;
    ground.colour = kit::colour::list;
    scene.list.items.push_back(ground);
    kit::Item edge;
    edge.role = kit::Role::outline;
    edge.rect = panel;
    edge.colour = kit::colour::control_border;
    scene.list.items.push_back(edge);
    add_text(
        scene.list,
        {panel.x + 8,
         panel.y + 6,
         std::max(panel.width - 16, int32_t{0}),
         kit::compact_metrics.regular_line},
        show("Your install ID"),
        kit::FontRole::regular,
        kit::colour::text
    );
    add_paragraph(
        scene.list,
        fonts,
        panel.x + 8,
        panel.y + 6 + kit::compact_metrics.regular_line + 2,
        std::max(panel.width - 16, int32_t{1}),
        panel_body,
        kit::FontRole::small,
        kit::colour::hint
    );
    row += panel_height + 8;

    const int32_t hint_room = std::max(text_width - 30, int32_t{1});
    const auto extra_for = [&](std::string_view hint) {
        return std::max(
            paragraph_height(fonts, hint_room, hint, kit::FontRole::small) -
                kit::compact_metrics.small_line,
            int32_t{0}
        );
    };
    const int32_t on_height = card_height + extra_for(on_hint);
    const int32_t off_height = card_height + extra_for(off_hint);
    const kit::Rect on_rect{text_left, row, text_width, on_height};
    const kit::Rect off_rect{text_left, row + on_height + 8, text_width, off_height};
    kit::ChoiceCardLook on_look;
    on_look.title = on_title;
    on_look.hint = on_hint;
    on_look.chosen = session.model.online_on;
    kit::ChoiceCardLook off_look;
    off_look.title = off_title;
    off_look.hint = off_hint;
    off_look.chosen = !session.model.online_on;
    kit::add_choice_card(scene.list, on_rect, on_look, on_id, control_name(Step::online, "on"));
    kit::add_choice_card(
        scene.list, off_rect, off_look, off_id, control_name(Step::online, "not-now")
    );
    order.insert(order.begin(), off_id);
    order.insert(order.begin(), on_id);
    scene.list.tab_order = std::move(order);
}

/// The kind of place a source row names.
///
/// @param mark the kind of place
/// @return the kind, a catalogue text
std::string_view source_kind(SourceMark mark) noexcept {
    switch (mark) {
    case SourceMark::gog:
        return "GOG installer";
    case SourceMark::package:
        return "Installer";
    case SourceMark::demo:
        return "Demo installer";
    case SourceMark::disc:
        return "Disk image";
    case SourceMark::app:
        return "Application";
    case SourceMark::folder:
        break;
    }
    return "Folder";
}

/// The points between a list and its scroll bar, and between the copying
/// panel's edge and the bar inside it.
constexpr int32_t kBarGap = 4;
/// A scroll bar's well: the thumb and its border.
constexpr int32_t kWellWidth = kit::compact_metrics.scroll_thumb_width + 2;
/// How far a press beside the well still holds the scroll bar, either side.
constexpr int32_t kBarReach = 3;
/// The room kept above and below the row a list follows, so its edge and a
/// focus ring around it stay in view.
constexpr int32_t kFollowMargin = 4;

/// Returns where a list that does not fit scrolls, and how far.
///
/// The list keeps the offset the player left it at. Until the player
/// scrolls it, it moves the least from there that shows the row it follows
/// whole.
///
/// @param view what the list is seen through, in points
/// @param well the scroll bar's well, as high as the view or a little less
/// @param content_height the whole list's height, in points
/// @param scroll where the player left the list
/// @param follow_top the top of the row it follows before scrolling, in points
/// @param follow_height that row's height; 0 follows nothing
/// @param follow_last true when that row is the last
/// @return the scroll area
kit::ScrollArea list_area(
    const kit::Rect& view,
    const kit::Rect& well,
    int32_t content_height,
    const ListScroll& scroll,
    int32_t follow_top,
    int32_t follow_height,
    bool follow_last
) noexcept {
    kit::ScrollArea area;
    area.view = view;
    area.well = well;
    area.hit = {well.x - kBarReach, well.y, well.width + 2 * kBarReach, well.height};
    area.page_step = std::max(view.height - list_step, list_step);
    area.content_height = content_height;
    area.limit = kit::ScrollArea::limit_for(content_height, view.height);
    area.offset = std::clamp(scroll.offset, int32_t{0}, area.limit);
    if (!scroll.held && follow_height > 0)
        area.offset = area.offset_showing(follow_top, follow_height, follow_last);
    return area;
}

/// Adds a list's scroll bar.
///
/// @param[in,out] list the display list
/// @param area where the list scrolls
/// @param scroll the press on it, which lights it while it is held
void add_list_bar(kit::DisplayList& list, const kit::ScrollArea& area, const ListScroll& scroll) {
    kit::Item bar;
    bar.role = kit::Role::scroll_bar;
    bar.rect = area.well;
    bar.look = kit::ScrollBarLook{
        area.thumb(kit::compact_metrics.least_thumb_height), scroll.dragging && scroll.by_bar
    };
    list.items.push_back(std::move(bar));
}

/// Clips what was added to a display list since a point in it.
///
/// @param[in,out] list the display list
/// @param items_from the first item to clip
/// @param controls_from the first control to clip
/// @param clip what drawing and a press may reach
void clip_since(
    kit::DisplayList& list, std::size_t items_from, std::size_t controls_from, const kit::Rect& clip
) {
    for (std::size_t at = items_from; at < list.items.size(); ++at)
        list.items[at].clip = clip;
    for (std::size_t at = controls_from; at < list.controls.size(); ++at)
        list.controls[at].clip = clip;
}

/// Returns a footer button's width: button_width, or the caption with the
/// same inset the footer's buttons keep either side of the word. Without
/// the game's fonts, or with fonts that have no glyphs, the caption is
/// estimated as the footer's own buttons estimate theirs, so the words the
/// modern fonts draw stay inside the box.
///
/// @param fonts the fonts; null estimates the caption
/// @param caption the button's words
/// @return the width, in points
int32_t footer_button_width(const kit::Fonts* fonts, std::string_view caption) {
    const int32_t text = measure_of(fonts, kit::FontRole::small)(caption);
    return std::max(
        kit::compact_metrics.button_width, text + 2 * kit::compact_metrics.choice_text_inset
    );
}

/// One row of the game step's column.
struct GameRow {
    int32_t height{};                       ///< how tall it is, in points
    int32_t gap{};                          ///< the room under it before the next row
    kit::ControlId first{};                 ///< its first control
    int32_t controls{1};                    ///< how many follow on from it, by number
    kit::ControlId button{kit::no_control}; ///< one more control in it, of another number
    std::function<void(int32_t)> add{};     ///< adds it to the scene with its top there
};

/// One label laid out on a row that wraps.
struct Spot {
    std::string text{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
};

/// Puts the next label of a wrapping row down.
///
/// @param[in,out] spots the labels so far
/// @param text its words
/// @param label_width its width, in points
/// @param room the row's width
/// @param step how far one line is under the next
/// @param gap the room between two labels
void add_spot(
    std::vector<Spot>& spots,
    std::string text,
    int32_t label_width,
    int32_t room,
    int32_t step,
    int32_t gap
) {
    Spot spot;
    if (!spots.empty()) {
        const Spot& last = spots.back();
        spot.x = last.x + last.width + gap;
        spot.y = last.y;
        if (spot.x + label_width > room) {
            spot.x = 0;
            spot.y += step;
        }
    }
    spot.text = std::move(text);
    spot.width = label_width;
    spots.push_back(std::move(spot));
}

/// The words of one way to set a game up.
///
/// @param offer the game
/// @param how the way
/// @return the words, in the language in use
std::string way_caption(const GameOffer& offer, How how) {
    switch (how) {
    case How::locate:
        return show("Locate…");
    case How::copy:
        return show("Copy from a disc or installer");
    case How::demo:
        return show(offer.demo_downloading ? "Cancel download" : "Play the demo");
    case How::not_now:
        break;
    }
    return show("Not now");
}

/// The automation word of one way to set a game up.
///
/// @param how the way
/// @return locate, copy, demo or not-now
std::string_view way_word(How how) noexcept {
    switch (how) {
    case How::locate:
        return "locate";
    case How::copy:
        return "copy";
    case How::demo:
        return "demo";
    case How::not_now:
        break;
    }
    return "not-now";
}

/// The line that says what a game's chosen way does.
///
/// @param offer the game
/// @return the line, in the language in use
std::string way_line(const GameOffer& offer) {
    switch (offer.how) {
    case How::locate:
        if (!offer.problem.empty())
            return offer.problem;
        if (offer.folder.empty())
            return show("Choose the folder the game is installed in.");
        return filled("Plays from {folder}", {{"folder", offer.folder}});
    case How::copy:
        return offer.sources.empty()
                   ? show("Choose the disc, the installer or the folder to copy it from.")
                   : std::string{};
    case How::demo:
        if (!offer.demo_line.empty())
            return offer.demo_line;
        return show("The demo is ready to play.");
    case How::not_now:
        break;
    }
    return show("Library › Games can set it up later.");
}

/// The line that says where the copies go, and with several their whole size.
///
/// @param model the model
/// @return the line, in the language in use; empty when no game is copied
std::string copies_line(const Model& model) {
    const std::size_t copied = copied_games(model);
    if (copied == 0)
        return {};
    uint64_t bytes = 0;
    std::size_t sized = 0;
    for (const GameOffer& offer : model.games) {
        if (!lists_places(offer) || offer.source < 0 ||
            offer.source >= static_cast<int32_t>(offer.sources.size()))
            continue;
        bytes += offer.sources[static_cast<std::size_t>(offer.source)].bytes;
        ++sized;
    }
    if (copied < 2 || sized < copied || bytes == 0)
        return show("Copies go to Documents › Open Annihilation");
    return filled(
        "Copies go to Documents › Open Annihilation · {size} in all", {{"size", size_words(bytes)}}
    );
}

/// A game's name in the automation names of its own controls.
///
/// @param offer the game
/// @param control the control's word
/// @return first-run.game.<game>.<control>
std::string offer_name(const GameOffer& offer, std::string_view control) {
    std::string word = offer.token;
    word += '.';
    word += control;
    return control_name(Step::game, word);
}

/// Builds the game step's rows for a column's width.
class GameRows {
  public:

    /// @param scene the scene the rows are added to
    /// @param session the session
    /// @param metrics the size class's sizes
    /// @param fonts the fonts; null estimates
    /// @param left the column's left
    /// @param column the column's width
    GameRows(
        Scene& scene,
        const Session& session,
        const kit::Metrics& metrics,
        const kit::Fonts* fonts,
        int32_t left,
        int32_t column
    )
        : scene_(scene), session_(session), metrics_(metrics), fonts_(fonts), left_(left),
          column_(column) {}

    /// Builds the rows of every game offered, in order. With two games each
    /// has a card that ticks it, and the button that asks for a place stands
    /// on that card, or under the places of a game with no ways to choose;
    /// with one, that button is the caller's.
    ///
    /// @return the rows, top to bottom
    [[nodiscard]] std::vector<GameRow> all() const {
        const Model& model = session_.model;
        const bool several = offered_games(model) > 1;
        std::vector<GameRow> rows;
        int32_t place = 0;
        for (std::size_t game = 0; game < model.games.size(); ++game) {
            const GameOffer& offer = model.games[game];
            if (!offer.offered)
                continue;
            if (several)
                rows.push_back(tick_row(game));
            if (offer.ways && (offer.ticked || !several))
                rows.push_back(ways_row(game));
            if (!lists_places(offer))
                continue;
            for (std::size_t at = 0; at < offer.sources.size(); ++at)
                rows.push_back(source_row(offer, at, place++));
            if (several && !offer.ways)
                rows.push_back(another_row(game));
        }
        return rows;
    }

    /// Builds the row of the button that asks for a place to copy a game from.
    ///
    /// @param game the game, by its index in the model
    /// @return the row
    [[nodiscard]] GameRow another_row(std::size_t game) const {
        GameRow row;
        row.height = kit::compact_metrics.button_height;
        row.gap = metrics_.padding;
        row.first = another_id(game);
        row.add = [this, game](int32_t top) {
            const int32_t width = another_width(game);
            add_another(
                game,
                {left_ + std::max((column_ - width) / 2, int32_t{0}),
                 top,
                 width,
                 kit::compact_metrics.button_height}
            );
        };
        return row;
    }

  private:

    // The choice card's text starts after the radio, and stops short of the card's right edge.
    static constexpr int32_t kTextInset = 24;
    static constexpr int32_t kTextEnd = 6;
    static constexpr int32_t kCardPad = 6;
    static constexpr int32_t kWayGap = 6;

    [[nodiscard]] int32_t words_width() const noexcept {
        return std::max(column_ - kTextInset - kTextEnd, int32_t{1});
    }

    [[nodiscard]] int32_t another_width(std::size_t game) const {
        return std::min(
            footer_button_width(fonts_, place_caption(session_.model.games[game])),
            std::max(column_, int32_t{1})
        );
    }

    void add_another(std::size_t game, const kit::Rect& rect) const {
        const GameOffer& offer = session_.model.games[game];
        std::vector<kit::ControlId> unused;
        add_button(
            scene_.list,
            unused,
            rect,
            another_id(game),
            game == 0 ? control_name(Step::game, "locate") : offer_name(offer, "another"),
            place_caption(offer),
            true,
            kit::ButtonStyle::plain
        );
    }

    /// The card that ticks a game: its name, and what its chosen way does.
    [[nodiscard]] GameRow tick_row(std::size_t game) const {
        const GameOffer& offer = session_.model.games[game];
        kit::ChoiceCardLook card;
        card.title = offer.name;
        card.hint = way_line(offer);
        card.chosen = offer.ticked;
        card.box = true;
        GameRow row;
        // A game whose place is chosen says the rest on that place's card.
        row.height = 2 * kCardPad + kit::compact_metrics.regular_line;
        if (!card.hint.empty())
            row.height = std::max(
                row.height + kit::compact_metrics.hint_gap +
                    paragraph_height(fonts_, words_width(), card.hint, kit::FontRole::small),
                kit::choice_card_height()
            );
        // A ticked game's ways sit close under its card.
        row.gap = offer.ticked && offer.ways ? kWayGap : metrics_.padding;
        row.first = tick_id + static_cast<int32_t>(game);
        if (offer.ways && lists_places(offer))
            row.button = another_id(game);
        row.add = [this, card, id = row.first, high = row.height, name = offer_name(offer, "tick")](
                      int32_t top
                  ) {
            kit::add_choice_card(scene_.list, {left_, top, column_, high}, card, id, name);
        };
        return row;
    }

    /// The ways to set a game up, side by side, wrapped where they do not fit.
    /// The way in effect is marked once the game has what it needs, and
    /// copying as soon as it is chosen, for its places show under it. A
    /// demo that is arriving has a plain button that cancels it. With one
    /// game the row is centred, as the rest of the step is. With two, the
    /// button that asks for a place to copy from comes after the ways, and
    /// stands on the game's card over them, at the end of its name's line.
    [[nodiscard]] GameRow ways_row(std::size_t game) const {
        const GameOffer& offer = session_.model.games[game];
        const int32_t high = kit::compact_metrics.button_height;
        std::vector<How> ways{How::locate, How::copy};
        if (offer.demo_offered)
            ways.push_back(How::demo);
        std::vector<Spot> spots;
        for (const How how : ways) {
            std::string caption = way_caption(offer, how);
            // The mark takes a square of the row's height before the words.
            const int32_t width = std::min(
                room_for(fonts_, caption) + high + 2 * kit::compact_metrics.choice_text_inset,
                column_
            );
            add_spot(spots, std::move(caption), width, column_, high + kWayGap, kWayGap);
        }
        const bool several = offered_games(session_.model) > 1;
        const bool asks = several && lists_places(offer);
        if (!several)
            centre(spots);
        GameRow row;
        row.height = spots.back().y + high;
        // A ticked game's places sit close under its ways.
        row.gap = asks && !offer.sources.empty() ? kWayGap : metrics_.padding;
        row.first = way_control(game, How::locate);
        row.controls = ways_count;
        const int32_t name_up = tick_row(game).height + kWayGap - kCardPad;
        row.add = [this, game, ways, spots, asks, name_up](int32_t top) {
            const GameOffer& shown = session_.model.games[game];
            for (std::size_t at = 0; at < ways.size(); ++at) {
                const kit::Rect place{
                    left_ + spots[at].x, top + spots[at].y, spots[at].width, high
                };
                if (ways[at] == How::demo && shown.demo_downloading) {
                    std::vector<kit::ControlId> unused;
                    add_button(
                        scene_.list,
                        unused,
                        place,
                        way_control(game, How::demo),
                        offer_name(shown, way_word(How::demo)),
                        spots[at].text,
                        true,
                        kit::ButtonStyle::plain
                    );
                    continue;
                }
                kit::RadioLook look;
                look.caption = spots[at].text;
                look.on = shown.how == ways[at] && (ways[at] == How::copy || offer_ready(shown));
                kit::add_radio(
                    scene_.list,
                    place,
                    look,
                    way_control(game, ways[at]),
                    offer_name(shown, way_word(ways[at]))
                );
            }
            if (asks) {
                const int32_t width = another_width(game);
                const int32_t button_left = left_ + column_ - kCardPad - width;
                // The first control under a press takes it, so the card's
                // ends where the button on it begins.
                for (kit::Control& control : scene_.list.controls)
                    if (control.id == tick_id + static_cast<int32_t>(game))
                        control.rect.width = button_left - kWayGap - control.rect.x;
                add_another(game, {button_left, top - name_up, width, high});
            }
        };
        return row;
    }

    /// Moves each line of a wrapped row to the middle of the column.
    void centre(std::vector<Spot>& spots) const {
        for (auto first = spots.begin(); first != spots.end();) {
            const auto last = std::find_if(first, spots.end(), [y = first->y](const Spot& spot) {
                return spot.y != y;
            });
            const int32_t wide = std::prev(last)->x + std::prev(last)->width;
            for (; first != last; ++first)
                first->x += std::max((column_ - wide) / 2, int32_t{0});
        }
    }

    /// The parts a place holds, each with its size, in lines that never part
    /// a size from its name.
    [[nodiscard]] std::vector<std::string>
    part_lines(const GameSource& source, int32_t width) const {
        const kit::Measure measure = measure_of(fonts_, kit::FontRole::small);
        std::vector<std::string> lines;
        for (const SourceChip& chip : source.chips) {
            if (!chip.held || chip.name.empty())
                continue;
            std::string part = chip.name;
            if (chip.bytes > 0)
                part += " " + size_words(chip.bytes);
            if (!lines.empty()) {
                const std::string longer = lines.back() + " · " + part;
                if (measure(longer) <= width) {
                    lines.back() = longer;
                    continue;
                }
            }
            lines.push_back(std::move(part));
        }
        return lines;
    }

    /// One place a game can be copied from: what it is, how much a copy of it
    /// takes, and what it holds with each part's own size.
    [[nodiscard]] GameRow source_row(const GameOffer& offer, std::size_t at, int32_t place) const {
        const GameSource& source = offer.sources[at];
        const int32_t text_w = words_width();
        const bool folder = source.mark == SourceMark::folder && !source.detail.empty();
        kit::ChoiceCardLook card;
        card.title = folder ? source.detail : source.title;
        card.chosen = offer.source == static_cast<int32_t>(at);
        card.hint = show(source_kind(source.mark));
        for (const std::string& part :
             {folder ? std::string{} : source.detail,
              source.bytes > 0 ? size_words(source.bytes) : std::string{},
              source.status}) {
            if (part.empty())
                continue;
            card.hint += " · ";
            card.hint += part;
        }
        const std::vector<std::string> parts = part_lines(source, text_w);
        const int32_t parts_down =
            kCardPad + kit::compact_metrics.regular_line + kit::compact_metrics.hint_gap +
            paragraph_height(fonts_, text_w, card.hint, kit::FontRole::small) +
            kit::compact_metrics.hint_gap;
        int32_t parts_high = 0;
        for (const std::string& line : parts)
            parts_high += paragraph_height(fonts_, text_w, line, kit::FontRole::small);
        GameRow row;
        row.height = std::max(parts_down + parts_high + kCardPad, kit::choice_card_height());
        row.gap = metrics_.padding;
        row.first = source_id + place;
        row.add = [this, card, parts, parts_down, text_w, place, tall = row.height](int32_t top) {
            kit::add_choice_card(
                scene_.list,
                {left_, top, column_, tall},
                card,
                source_id + place,
                control_name(Step::game, "source." + std::to_string(place))
            );
            int32_t line_top = top + parts_down;
            for (const std::string& line : parts)
                line_top = add_paragraph(
                    scene_.list,
                    fonts_,
                    left_ + kTextInset,
                    line_top,
                    text_w,
                    line,
                    kit::FontRole::small,
                    kit::colour::quiet
                );
        };
        return row;
    }

    Scene& scene_;
    const Session& session_;
    const kit::Metrics& metrics_;
    const kit::Fonts* fonts_;
    int32_t left_;
    int32_t column_;
};

/// Finds the row the game step's list keeps in view: the one the focus is
/// on, else the chosen place.
///
/// @param session the session
/// @param rows the rows
/// @return its index; -1 for none
int32_t followed_row(const Session& session, const std::vector<GameRow>& rows) noexcept {
    const int32_t chosen = chosen_row(session.model);
    for (const kit::ControlId wanted :
         {session.interaction.focused, chosen < 0 ? kit::no_control : source_id + chosen}) {
        for (std::size_t at = 0; at < rows.size(); ++at) {
            if (wanted != kit::no_control &&
                (wanted == rows[at].button ||
                 (wanted >= rows[at].first && wanted < rows[at].first + rows[at].controls)))
                return static_cast<int32_t>(at);
        }
    }
    return -1;
}

/// Returns the line under the title of a step about one game.
///
/// @param how how the game is set up
/// @return the line, a catalogue text
std::string_view way_note(How how) noexcept {
    switch (how) {
    case How::locate:
        return "Nothing is installed and your files are not changed.";
    case How::demo:
        return "Copies go to Documents › Open Annihilation";
    case How::copy:
    case How::not_now:
        break;
    }
    return "OA copies the game once. The installation is left as it is.";
}

/// One control of a question over a step: the question's own number for it,
/// the step's number, and its automation word.
struct QuestionPart {
    kit::ControlId own{};
    kit::ControlId id{};
    std::string word{};
};

/// Lays a question over a step.
///
/// The step stays drawn under a dim. Only the question's buttons take the
/// keys and the pointer: the step's own controls and its list are left out
/// while it shows.
///
/// @param[in,out] scene the laid-out step
/// @param step the step, for the automation names
/// @param question the question
/// @param controls its buttons, left to right, then the texts automation reads
/// @param fonts the fonts
void lay_question(
    Scene& scene,
    Step step,
    kit::Question question,
    const std::vector<QuestionPart>& controls,
    const kit::Fonts* fonts
) {
    // The scene's focus ring marks the button the keys are on.
    question.marked = kit::no_control;
    const kit::PlacedQuestion placed = kit::place_question(question, fonts);
    const kit::DisplayList box = kit::question_list(question, fonts);
    const int32_t width = placed.width;
    const kit::Point at{
        std::max((scene.width - width) / 2, int32_t{0}),
        std::max((scene.height - placed.height) / 2, int32_t{0}),
    };
    scene.question = {at.x, at.y, width, placed.height};
    scene.list.controls.clear();
    scene.list.tab_order.clear();
    scene.list_scroll = {};
    scene.over_from = scene.list.items.size();
    kit::Item dim;
    dim.role = kit::Role::blend;
    dim.rect = {0, 0, scene.width, scene.height};
    dim.colour = kit::colour::backdrop;
    dim.opacity = kit::menu_backdrop_opacity;
    scene.list.items.push_back(dim);
    const auto part_of = [&controls](kit::ControlId own) {
        const auto found = std::ranges::find(controls, own, &QuestionPart::own);
        return found == controls.end() ? nullptr : &*found;
    };
    const auto moved = [&at](kit::Rect rect) {
        if (rect.width > 0 && rect.height > 0)
            rect = {rect.x + at.x, rect.y + at.y, rect.width, rect.height};
        return rect;
    };
    // The question is drawn on a canvas placed at its corner, so its parts
    // keep its own points. Its controls are moved into the window's.
    scene.question_list.items = box.items;
    for (kit::Item& item : scene.question_list.items) {
        if (item.control != kit::no_control) {
            const QuestionPart* part = part_of(item.control);
            item.control = part != nullptr ? part->id : kit::no_control;
        }
    }
    for (kit::Control control : box.controls) {
        const QuestionPart* part = part_of(control.id);
        if (part == nullptr)
            continue;
        control.id = part->id;
        control.rect = moved(control.rect);
        control.clip = moved(control.clip);
        control.name = control_name(step, part->word);
        if (control.focusable)
            scene.list.tab_order.push_back(control.id);
        scene.list.controls.push_back(std::move(control));
    }
}

/// The check of the game step, a question the host gives: its code stands in
/// a title's size, for the player reads it from here and types it elsewhere.
///
/// @param[in,out] scene the laid-out game step
/// @param session the session, with a check
/// @param frame the room
/// @param fonts the fonts
void lay_check(
    Scene& scene, const Session& session, const kit::Frame& frame, const kit::Fonts* fonts
) {
    kit::Question question = *session.model.check;
    question.size_class = frame.size_class;
    std::vector<QuestionPart> controls;
    for (std::size_t at = 0; at < question.buttons.size(); ++at)
        controls.push_back(
            {static_cast<kit::ControlId>(at),
             check_id + static_cast<kit::ControlId>(at),
             "check." + question.buttons[at].id}
        );
    controls.push_back({kit::notice_body, check_text_id, "check.text"});
    controls.push_back({kit::question_code, check_code_id, "check.code"});
    lay_question(scene, Step::game, std::move(question), controls, fonts);
    std::vector<kit::Item>& items = scene.question_list.items;
    const auto code = std::ranges::find(items, check_code_id, &kit::Item::control);
    if (code == items.end())
        return;
    // Clear of the frame round it.
    constexpr int32_t kClear = 4;
    scene.code = kit::inset(code->rect, kit::Insets{kClear, kClear, kClear, kClear});
    scene.code_text = std::move(code->text);
    items.erase(code);
}

/// Lays the game step out: the games offered, how each is set up, and the
/// places found to copy from.
///
/// The column is as wide as Settings' panel, and its rows are separated by
/// the panel's padding. With one game the step is about that game: its ways,
/// its places, and the button that asks for a place under them. With two, each
/// has a card that ticks it, and its ways and places show while it is ticked.
/// Rows that do not fit above the lines under them scroll, with a scroll bar
/// right of them.
///
/// @param[in,out] scene the scene
/// @param session the session
/// @param frame the room
/// @param fonts the fonts
void lay_game(
    Scene& scene, const Session& session, const kit::Frame& frame, const kit::Fonts* fonts
) {
    const int32_t width = frame.area.width;
    const int32_t height = frame.area.height;
    const Model& model = session.model;
    std::vector<kit::ControlId> footer;
    add_chrome(scene, footer, session, width, height, true, true, nullptr, fonts);
    const Band band = content_band(width, height);
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    int32_t column = std::min(band.width, metrics.dialog_width);
    const int32_t left = band.left + std::max((band.width - column) / 2, int32_t{0});

    const bool several = offered_games(model) > 1;
    std::size_t only = 0;
    while (only + 1 < model.games.size() && !model.games[only].offered)
        ++only;
    const GameOffer& single = model.games[only];
    const int32_t list_top =
        add_title(
            scene,
            fonts,
            band,
            several ? show("Choose Your Games") : single.title,
            several ? show("Tick each game to set up. A game left out can be added later.")
                    : show(way_note(single.how))
        ) +
        metrics.padding;

    // Under the rows: the button that asks for one game's place, a line, whose
    // room is kept while no game is copied, and with a
    // controller the band's last line, which its hint takes.
    const bool another = !several && lists_places(single);
    const std::string line = several || (lists_places(single) && !single.sources.empty())
                                 ? copies_line(model)
                                 : way_line(single);
    const int32_t button_height = kit::compact_metrics.button_height;
    const int32_t under_rows = metrics.padding + (another ? button_height + 8 : 0) +
                               paragraph_height(fonts, column, line, kit::FontRole::small) +
                               (model.controller ? kit::compact_metrics.small_line : int32_t{0});
    const int32_t room = std::max(band.top + band.height - under_rows - list_top, int32_t{0});

    const auto height_of = [&](const std::vector<GameRow>& rows) {
        int32_t total = 0;
        for (const GameRow& row : rows)
            total += row.height + row.gap;
        return rows.empty() ? 0 : total - rows.back().gap;
    };
    GameRows builder(scene, session, metrics, fonts, left, column);
    std::vector<GameRow> rows = builder.all();
    const bool scrolls = height_of(rows) > room;
    if (scrolls && left + column + kBarGap + kWellWidth > band.left + band.width)
        // No room right of the rows for the scroll bar, so the rows give it theirs.
        column = std::max(column - kBarGap - kWellWidth, int32_t{1});
    const GameRows fitted(scene, session, metrics, fonts, left, column);
    rows = fitted.all();
    const int32_t content_height = height_of(rows);

    kit::ScrollArea area;
    kit::Rect clip{};
    if (scrolls) {
        const int32_t followed = followed_row(session, rows);
        int32_t follow_top = list_top - kFollowMargin;
        for (int32_t at = 0; at < followed; ++at)
            follow_top +=
                rows[static_cast<std::size_t>(at)].height + rows[static_cast<std::size_t>(at)].gap;
        area = list_area(
            {left, list_top, column, room},
            {left + column + kBarGap, list_top, kWellWidth, room},
            content_height,
            session.source_list,
            followed < 0 ? 0 : follow_top,
            followed < 0 ? 0 : rows[static_cast<std::size_t>(followed)].height + 2 * kFollowMargin,
            followed + 1 == static_cast<int32_t>(rows.size())
        );
        scene.list_scroll = area;
        // The focus ring stands just outside a row, so the clip leaves it
        // room at the sides.
        clip = {
            left - kFollowMargin, list_top, column + 2 * kFollowMargin, std::max(room, int32_t{1})
        };
    }

    const std::size_t items_from = scene.list.items.size();
    const std::size_t controls_from = scene.list.controls.size();
    int32_t top = list_top - area.offset;
    for (const GameRow& row : rows) {
        row.add(top);
        top += row.height + row.gap;
    }
    if (scrolls) {
        clip_since(scene.list, items_from, controls_from, clip);
        add_list_bar(scene.list, area, session.source_list);
        top = list_top + room + metrics.padding;
    }
    if (another) {
        fitted.another_row(only).add(top);
        top += button_height + 8;
    }
    // Tab goes down the rows, then along the footer.
    std::vector<kit::ControlId> order;
    for (std::size_t at = controls_from; at < scene.list.controls.size(); ++at)
        order.push_back(scene.list.controls[at].id);
    order.insert(order.end(), footer.begin(), footer.end());
    add_paragraph(
        scene.list,
        fonts,
        left,
        top,
        column,
        line,
        kit::FontRole::small,
        kit::colour::quiet,
        kit::Align::centre
    );
    if (model.controller) {
        add_paragraph(
            scene.list,
            fonts,
            left,
            band.top + band.height - kit::compact_metrics.small_line,
            column,
            show("A continues. B goes back."),
            kit::FontRole::small,
            kit::colour::hint,
            kit::Align::centre
        );
    }
    scene.list.tab_order = std::move(order);
    if (model.check)
        lay_check(scene, session, frame, fonts);
}

/// The copy row the copying step's list follows: the bundle being copied;
/// else the first that differs; else the first whose result is a note; else
/// the last that is done.
///
/// @param copy the copy
/// @return its index; -1 when no bundle has started
int32_t followed_bundle(const CopyView& copy) noexcept {
    const auto count = static_cast<int32_t>(copy.bundles.size());
    const auto first_where = [&](auto test) {
        for (int32_t index = 0; index < count; ++index) {
            if (test(copy.bundles[static_cast<std::size_t>(index)]))
                return index;
        }
        return int32_t{-1};
    };
    int32_t found =
        first_where([](const CopyBundle& bundle) { return bundle.phase == CopyPhase::copying; });
    if (found < 0)
        found =
            first_where([](const CopyBundle& bundle) { return bundle.phase == CopyPhase::differ; });
    if (found < 0)
        found = first_where([](const CopyBundle& bundle) {
            return bundle.phase == CopyPhase::done && bundle.note;
        });
    for (int32_t index = count - 1; found < 0 && index >= 0; --index) {
        if (copy.bundles[static_cast<std::size_t>(index)].phase == CopyPhase::done)
            found = index;
    }
    return found;
}

/// The lines the copying step says beside its bar.
struct CopyLines {
    std::string overall{}; ///< how far the copy has got
    std::string turn{};    ///< which game of several this is; empty for one
    std::string status{};  ///< how long is left, or what the check found
};

/// Writes the lines beside the copying step's bar.
///
/// @param copy the copy
/// @return the lines, in the language in use
CopyLines copy_lines(const CopyView& copy) {
    CopyLines lines;
    lines.overall = copy_progress_text(copy);
    if (copy.games > 1)
        lines.turn = filled(
            "Game {n} of {count}",
            {{"n", std::to_string(copy.game)}, {"count", std::to_string(copy.games)}}
        );
    if (copy_failed(copy))
        return lines;
    if (!copy.checked) {
        if (!copy.hashing)
            lines.status = copy.paused ? show("Paused") : copy.remaining;
        return lines;
    }
    const bool matches = std::ranges::none_of(copy.bundles, [](const CopyBundle& bundle) {
        return bundle.phase == CopyPhase::differ;
    });
    lines.status = matches ? show("Every file was checked.") : copy.verdict;
    if (!copy.next_game.empty())
        lines.status += " " + filled("{game} is next.", {{"game", copy.next_game}});
    return lines;
}

/// Draws a bar with nothing to count yet: a short part of it goes along the
/// track and comes in again at its start.
///
/// @param[in,out] list the display list
/// @param bar the bar
/// @param time_ms how long it has moved
/// @param reduced_motion the part stands still in the middle
void add_waiting_bar(
    kit::DisplayList& list, const kit::Rect& bar, uint32_t time_ms, bool reduced_motion
) {
    constexpr uint32_t kPeriodMs = 1600;
    kit::add_progress(list, bar, 0, 1);
    const int32_t part = bar.width / 5;
    const auto gone = static_cast<int32_t>(
        static_cast<int64_t>(bar.width + part) * (time_ms % kPeriodMs) / kPeriodMs
    );
    const int32_t left = reduced_motion ? (bar.width - part) / 2 : gone - part;
    const int32_t from = std::max(left, int32_t{0});
    const int32_t to = std::min(left + part, bar.width);
    if (to > from)
        kit::add_progress(list, {bar.x + from, bar.y, to - from, bar.height}, 1, 1);
}

/// What a bundle's row of the copying step says at its right: how much of it
/// is copied while it copies, else its own size.
///
/// @param bundle the bundle
/// @return the words, in the language in use; empty when its size is not known
std::string bundle_size(const CopyBundle& bundle) {
    if (bundle.bytes == 0)
        return {};
    if (bundle.phase != CopyPhase::copying || bundle.bytes_done >= bundle.bytes)
        return size_words(bundle.bytes);
    return filled(
        "{done} of {total}",
        {{"done", size_words(bundle.bytes_done)}, {"total", size_words(bundle.bytes)}}
    );
}

/// The rows of the copying step's list, in points: the name's line with the
/// size at its right, and the bar under it.
constexpr int32_t kCopyBarDown = kit::compact_metrics.regular_line + 3;
constexpr int32_t kCopyBarHeight = 6;
constexpr int32_t kCopyRowLeast = kCopyBarDown + kCopyBarHeight + 3;
constexpr int32_t kCopyRowMost = kCopyRowLeast + 12;
/// The room between the list's edge and its rows.
constexpr int32_t kCopyPad = 6;

/// Adds one bundle's row. Its height is the same in every phase. A bundle
/// whose result is more than a match says it where its bar was.
///
/// @param[in,out] list the display list
/// @param fonts the fonts; null estimates
/// @param bundle the bundle
/// @param rect the row
/// @param paused the copy is paused
void add_copy_row(
    kit::DisplayList& list,
    const kit::Fonts* fonts,
    const CopyBundle& bundle,
    const kit::Rect& rect,
    bool paused
) {
    constexpr int32_t kGap = 8;
    const kit::Metrics& metrics = kit::compact_metrics;
    std::string size = bundle_size(bundle);
    const int32_t size_width =
        size.empty() ? 0
                     : std::min(measure_of(fonts, kit::FontRole::small)(size) + 2, rect.width / 2);
    add_text(
        list,
        {rect.x, rect.y, rect.width - size_width - kGap, metrics.regular_line},
        bundle.name,
        kit::FontRole::regular,
        kit::colour::text
    );
    add_text(
        list,
        {rect.x + rect.width - size_width,
         rect.y + metrics.regular_line - metrics.small_line - 1,
         size_width,
         metrics.small_line},
        std::move(size),
        kit::FontRole::small,
        kit::colour::quiet,
        kit::Align::right
    );
    const bool differs = bundle.phase == CopyPhase::differ;
    if (!bundle.amount.empty() && (differs || bundle.note)) {
        add_text(
            list,
            {rect.x, rect.y + metrics.regular_line, rect.width, metrics.small_line},
            bundle.amount,
            kit::FontRole::small,
            differs ? kit::colour::lock : kit::colour::hint
        );
        return;
    }
    kit::add_progress(
        list,
        {rect.x, rect.y + kCopyBarDown, rect.width, kCopyBarHeight},
        bundle.done,
        bundle.whole,
        paused && bundle.phase == CopyPhase::copying
    );
}

/// Lays the copying step's list in the room it has. Rows that do not fit
/// scroll by whole rows, so none is cut.
///
/// @param[in,out] scene the scene
/// @param session the session
/// @param fonts the fonts; null estimates
/// @param place the column, as high as the room for the list
void lay_copy_list(
    Scene& scene, const Session& session, const kit::Fonts* fonts, const kit::Rect& place
) {
    const CopyView& copy = session.model.copy;
    const auto count = static_cast<int32_t>(copy.bundles.size());
    const int32_t room = std::max(place.height - 2 * kCopyPad, int32_t{0});
    const int32_t fit = std::max(room / kCopyRowLeast, int32_t{1});
    const int32_t shown = std::min(count, fit);
    const int32_t step = std::clamp(room / shown, kCopyRowLeast, kCopyRowMost);
    const kit::Rect panel_rect{place.x, place.y, place.width, shown * step + 2 * kCopyPad};
    kit::Item panel;
    panel.role = kit::Role::fill;
    panel.rect = panel_rect;
    panel.colour = kit::colour::list;
    scene.list.items.push_back(panel);
    kit::Item edge;
    edge.role = kit::Role::bevel;
    edge.rect = panel_rect;
    edge.colour = kit::colour::edge_light;
    scene.list.items.push_back(edge);

    const int32_t inner_left = place.x + kit::compact_metrics.padding;
    int32_t inner_width = std::max(place.width - 2 * kit::compact_metrics.padding, int32_t{1});
    kit::ScrollArea area;
    const bool scrolls = shown < count;
    if (scrolls) {
        const kit::Rect well{
            place.x + place.width - 1 - kBarGap - kWellWidth,
            place.y + 1 + kBarGap,
            kWellWidth,
            std::max(panel_rect.height - 2 - 2 * kBarGap, int32_t{0})
        };
        inner_width = std::max(well.x - kBarGap - inner_left, int32_t{1});
        const int32_t followed = followed_bundle(copy);
        area = list_area(
            panel_rect,
            well,
            count * step + 2 * kCopyPad,
            session.copy_list,
            place.y + kCopyPad + followed * step,
            followed < 0 ? 0 : step,
            followed == count - 1
        );
        area.offset = std::min((area.offset + step / 2) / step * step, area.limit);
        scene.list_scroll = area;
    }
    const std::size_t rows_from = scene.list.items.size();
    // The room a row does not need stands half over it and half under it.
    const int32_t first_top = place.y + kCopyPad + (step - kCopyRowLeast) / 2 - area.offset;
    for (int32_t index = 0; index < count; ++index)
        add_copy_row(
            scene.list,
            fonts,
            copy.bundles[static_cast<std::size_t>(index)],
            {inner_left, first_top + index * step, inner_width, kCopyRowLeast},
            copy.paused
        );
    if (scrolls) {
        clip_since(
            scene.list,
            rows_from,
            scene.list.controls.size(),
            {place.x + 1, place.y + kCopyPad, place.width - 2, shown * step}
        );
        add_list_bar(scene.list, area, session.copy_list);
    }
}

/// Lays the copying step out: how far the copy has come over its bar, one row
/// a bundle, and where the copies go.
///
/// Every line has its place from the start, and keeps it while the line is
/// empty, so nothing moves while the copy runs. Only the reason a copy failed
/// takes more room than that, once the copy has ended.
///
/// @param[in,out] scene the scene
/// @param session the session
/// @param frame the room
/// @param fonts the fonts
void lay_copying(
    Scene& scene, const Session& session, const kit::Frame& frame, const kit::Fonts* fonts
) {
    const int32_t width = frame.area.width;
    const int32_t height = frame.area.height;
    std::vector<kit::ControlId> order;
    add_chrome(scene, order, session, width, height, false, true, nullptr, fonts);
    const Band band = content_band(width, height);
    // The column is the game step's: Settings' width, centred in the band.
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    const int32_t column = std::min(band.width, metrics.dialog_width);
    const int32_t left = band.left + std::max((band.width - column) / 2, int32_t{0});
    const CopyView& copy = session.model.copy;
    const bool failed = copy_failed(copy);

    std::string subtitle;
    if (!copy.from.empty())
        subtitle = filled("From {place}…", {{"place", copy.from}}) + " ";
    subtitle += show("OA copies the game once. The installation is left as it is.");
    const bool short_title = frame.size_class == kit::SizeClass::compact &&
                             (fonts == nullptr || !kit::modern_look(*fonts)) &&
                             !copy.compact_name.empty();
    std::string title = short_title ? filled(
                                          copy.checked ? "{name} is ready" : "Copying {name}",
                                          {{"name", show(copy.compact_name)}}
                                      )
                                    : show(copy.checked ? copy.ready_title : copy.title);
    int32_t row = add_title(scene, fonts, band, std::move(title), subtitle);
    row += 8;
    const CopyLines lines = copy_lines(copy);
    const int32_t turn_width = std::min(room_for(fonts, lines.turn), column / 2);
    add_text(
        scene.list,
        {left, row, column - turn_width, kit::compact_metrics.regular_line},
        lines.overall,
        kit::FontRole::regular,
        kit::colour::text
    );
    add_text(
        scene.list,
        {left + column - turn_width, row, turn_width, kit::compact_metrics.regular_line},
        lines.turn,
        kit::FontRole::regular,
        kit::colour::text,
        kit::Align::right
    );
    row += kit::compact_metrics.regular_line;
    add_text(
        scene.list,
        {left, row, column, kit::compact_metrics.small_line},
        lines.status,
        kit::FontRole::small,
        kit::colour::quiet
    );
    row += kit::compact_metrics.small_line + 4;
    const kit::Rect bar{left, row, column, 8};
    if (copy.opening)
        add_waiting_bar(scene.list, bar, session.pulse_ms, frame.reduced_motion);
    else
        kit::add_progress(scene.list, bar, copy.done, copy.whole, copy.paused);
    row += bar.height + 8;
    if (failed)
        row = add_paragraph(
                  scene.list,
                  fonts,
                  left,
                  row,
                  column,
                  copy.verdict,
                  kit::FontRole::regular,
                  kit::colour::text
              ) +
              8;

    // The foot of the band, from the bottom up: the controller's hint, where
    // the copies go, and the note, whose room is kept once the copy has ended.
    const std::string note = show("If OA stops, the copy carries on from here next time.");
    const std::string destination = show(copy.destination);
    const int32_t hint_top = band.top + band.height - kit::compact_metrics.small_line;
    const int32_t destination_top =
        hint_top - paragraph_height(fonts, column, destination, kit::FontRole::small);
    const int32_t note_top =
        destination_top - paragraph_height(fonts, column, note, kit::FontRole::small);

    if (!copy.bundles.empty())
        lay_copy_list(scene, session, fonts, {left, row, column, note_top - 8 - row});

    const auto add_foot = [&](int32_t top, std::string_view words, kit::Colour ink) {
        std::ignore = add_paragraph(
            scene.list,
            fonts,
            left,
            top,
            column,
            words,
            kit::FontRole::small,
            ink,
            kit::Align::centre
        );
    };
    if (!copy.checked && !failed)
        add_foot(note_top, note, kit::colour::quiet);
    add_foot(destination_top, destination, kit::colour::quiet);
    if (session.model.controller)
        add_foot(hint_top, show("A continues. B goes back."), kit::colour::hint);
    scene.list.tab_order = std::move(order);
    if (!copy.changed.empty())
        lay_question(
            scene,
            Step::copying,
            changed_question(session.model, frame.size_class),
            {{0, changed_choose_id, "changed.choose"},
             {1, changed_leave_id, "changed.leave"},
             {kit::notice_body, changed_text_id, "changed.text"}},
            fonts
        );
}

/// The points from an OA button to the outside of the ring that shows it lit.
constexpr int32_t spot_gap = 4;
/// That ring's thickness, in points.
constexpr int32_t spot_thickness = 2;

/// The outside of the ring round an OA button.
///
/// @param button the button; empty on a screen without it
/// @return the ring's rectangle; empty for an empty button
kit::Rect spot_ring(const kit::Rect& button) noexcept {
    if (button.width <= 0 || button.height <= 0)
        return {};
    return kit::grown(button, spot_gap);
}

/// How tall a coach card is for a body.
///
/// @param fonts the fonts; null estimates
/// @param width the card's width
/// @param body the body
/// @return the height, in points
int32_t coach_height(const kit::Fonts* fonts, int32_t width, std::string_view body) {
    const int32_t text =
        paragraph_height(fonts, std::max(width - 12, int32_t{1}), body, kit::FontRole::small);
    return 8 + kit::compact_metrics.regular_line + 4 + text + 8;
}

/// Lays the OA-buttons step out, over a clear layer.
///
/// @param[in,out] scene the scene
/// @param session the session
/// @param frame the room
/// @param fonts the fonts
void lay_buttons(
    Scene& scene, const Session& session, const kit::Frame& frame, const kit::Fonts* fonts
) {
    const int32_t width = frame.area.width;
    const int32_t height = frame.area.height;
    // The footer of the steps before, so the way on stays in one place. It
    // stops short of an OA button that stands in the menu's bottom corner.
    kit::SetupChromeLook footer;
    footer.width = width;
    footer.height = height;
    footer.skip = show(leave_word(session.model.leave));
    footer.back = show("Back");
    footer.next = show("Start playing");
    const int32_t rule_row =
        height - kit::compact_metrics.edge - kit::compact_metrics.footer_height - 1;
    for (const kit::Rect& button : {session.model.library_button, session.model.settings_button}) {
        if (button.width > 0 && button.y + button.height + spot_gap > rule_row)
            footer.width = std::min(footer.width, button.x - kit::compact_metrics.padding);
    }
    // The cards keep the panel's distance from the window's edges and from the
    // footer. The points cover a last part of a point, which the window cuts off.
    constexpr int32_t kMargin = kit::compact_metrics.padding;
    const kit::Rect room{
        kMargin,
        kMargin,
        std::max(width - 2 * kMargin, int32_t{0}),
        std::max(rule_row - 2 * kMargin, int32_t{0})
    };
    const StepPlace place = step_place(session.model.step, session.model.walk);
    kit::StepLook step;
    step.name = std::string(interface_text(place.name));
    step.pattern = std::string(interface_text(kit::step_line_pattern));
    step.index = place.index;
    step.count = place.count;
    const std::string heading = show("Two buttons for everything Open Annihilation adds");
    const std::string paragraph = show(
        "The Library is where you get mods, map packs and languages. Settings is where you change "
        "how Open Annihilation looks and plays. Everything else on this menu is the game's own."
    );
    const auto content_of = [&](int32_t panel_w) {
        const int32_t inner = std::max(panel_w - 20, int32_t{1});
        int32_t tall = 10;
        tall += kit::step_indicator_height();
        tall += 6;
        tall += paragraph_height(fonts, inner, heading, kit::FontRole::regular);
        tall += 6;
        tall += paragraph_height(fonts, inner, paragraph, kit::FontRole::small);
        tall += 10;
        return tall;
    };
    int32_t panel_width = std::min(int32_t{360}, std::max(width / 3, int32_t{220}));
    int32_t panel_left = kit::compact_metrics.padding;
    int32_t panel_top = kit::compact_metrics.padding;
    int32_t panel_height = content_of(panel_width);
    int32_t limit = width - kit::compact_metrics.padding;
    const auto stop_before = [&](const kit::Rect& button) {
        if (button.width <= 0 || button.height <= 0)
            return;
        if (button.y + button.height <= panel_top || button.y >= panel_top + panel_height)
            return;
        limit = std::min(limit, button.x - 8);
    };
    stop_before(session.model.library_button);
    stop_before(session.model.settings_button);
    panel_width = std::min(panel_width, std::max(limit - panel_left, int32_t{0}));
    panel_height = content_of(std::max(panel_width, int32_t{1}));
    if (panel_width < 180) {
        panel_width = std::min(std::max(width - 2 * panel_left, int32_t{0}), int32_t{420});
        panel_height = content_of(std::max(panel_width, int32_t{1}));
        panel_top = std::max(room.y + room.height - panel_height, int32_t{0});
    }
    const kit::Rect panel{panel_left, panel_top, panel_width, panel_height};

    const std::string library_body = show(
        "Switch games here. Get, update and switch mods, map packs and languages. A number shows "
        "how many packages you have added, besides the expansions copied with your game."
    );
    const std::string settings_body = show(
        "Open Annihilation's own settings: controls, graphics, the interface's size, downloads and "
        "your files."
    );
    int32_t card_width = coach_card_width(frame.size_class);
    if (card_width > room.width)
        card_width = std::max(room.width, int32_t{80});
    const int32_t library_height = coach_height(fonts, card_width, library_body);
    const int32_t settings_height = coach_height(fonts, card_width, settings_body);
    const CoachCards coaches = place_coaches(
        room,
        panel,
        session.model.library_button,
        session.model.settings_button,
        card_width,
        library_height,
        settings_height
    );
    scene.coach_library = coaches.library;
    scene.coach_settings = coaches.settings;

    kit::Item ground;
    ground.role = kit::Role::fill;
    ground.rect = panel;
    ground.colour = kit::colour::panel;
    scene.list.items.push_back(std::move(ground));
    kit::Item edge;
    edge.role = kit::Role::outline;
    edge.rect = panel;
    edge.colour = kit::colour::accent;
    scene.list.items.push_back(std::move(edge));

    int32_t row = panel.y + 10;
    const int32_t text_width = std::max(panel.width - 20, int32_t{1});
    kit::add_step_indicator(
        scene.list, {panel.x + 10, row, text_width, kit::step_indicator_height()}, step
    );
    row += kit::step_indicator_height();
    row += 6;
    row = add_paragraph(
        scene.list,
        fonts,
        panel.x + 10,
        row,
        text_width,
        heading,
        kit::FontRole::regular,
        kit::colour::text
    );
    row += 6;
    std::ignore = add_paragraph(
        scene.list,
        fonts,
        panel.x + 10,
        row,
        text_width,
        paragraph,
        kit::FontRole::small,
        kit::colour::hint
    );

    const auto add_ground = [&](const kit::Rect& rect, kit::Colour colour) {
        kit::Item item;
        item.role = kit::Role::fill;
        item.rect = rect;
        item.colour = colour;
        scene.list.items.push_back(std::move(item));
    };
    add_ground({0, rule_row, footer.width, height - rule_row}, kit::colour::band);
    add_ground({0, rule_row, footer.width, 1}, kit::colour::rule);
    if (footer.width < width)
        add_ground({footer.width - 1, rule_row, 1, height - rule_row}, kit::colour::rule);
    kit::SetupButtons buttons = kit::setup_buttons(fonts, footer);
    // Room for the ring that spreads from Start playing.
    buttons.back.x -= kit::compact_metrics.button_gap;

    std::vector<kit::ControlId> order;
    add_button(
        scene.list,
        order,
        buttons.skip,
        skip_id,
        control_name(Step::buttons, "skip"),
        footer.skip,
        true,
        kit::ButtonStyle::quiet
    );
    add_button(
        scene.list,
        order,
        buttons.back,
        back_id,
        control_name(Step::buttons, "back"),
        footer.back,
        true,
        kit::ButtonStyle::plain
    );
    kit::CallToActionLook call;
    call.caption = footer.next;
    call.enabled = true;
    call.time_ms = session.pulse_ms;
    call.reduced_motion = frame.reduced_motion;
    kit::add_call_to_action(
        scene.list, buttons.next, call, start_id, control_name(Step::buttons, "start")
    );
    order.push_back(start_id);

    kit::CoachMarkLook library_mark;
    library_mark.number = 1;
    library_mark.title = show("Library");
    library_mark.body = library_body;
    library_mark.target = spot_ring(session.model.library_button);
    kit::add_coach_mark(scene.list, coaches.library, library_mark);
    kit::CoachMarkLook settings_mark;
    settings_mark.number = 2;
    settings_mark.title = show("Settings");
    settings_mark.body = settings_body;
    settings_mark.target = spot_ring(session.model.settings_button);
    kit::add_coach_mark(scene.list, coaches.settings, settings_mark);
    scene.list.tab_order = std::move(order);
}

/// The list of the step on screen.
///
/// @param session the session
/// @return the game step's or the copying step's list; null on the other steps
ListScroll* list_of(Session& session) noexcept {
    if (session.model.step == Step::game)
        return &session.source_list;
    if (session.model.step == Step::copying)
        return &session.copy_list;
    return nullptr;
}

/// How far the step's list is moved up now. A list the player has scrolled
/// is where they left it, even when several turns or keys arrive before
/// the host lays the step out again.
///
/// @param session the session
/// @param scene the layout, with the list's scroll area
/// @return the offset, in points
int32_t list_offset(const Session& session, const Scene& scene) noexcept {
    const kit::ScrollArea& area = scene.list_scroll;
    const ListScroll* scroll = session.model.step == Step::game      ? &session.source_list
                               : session.model.step == Step::copying ? &session.copy_list
                                                                     : nullptr;
    if (scroll == nullptr || !scroll->held)
        return area.offset;
    return std::clamp(scroll->offset, int32_t{0}, std::max(area.limit, int32_t{0}));
}

/// Scrolls the step's list to an offset, and keeps it there.
///
/// @param[in,out] session the session
/// @param scene the layout, with the list's scroll area
/// @param offset how far the list is wanted moved up, in points
/// @return true when the list moved
bool scroll_list_to(Session& session, const Scene& scene, int32_t offset) noexcept {
    ListScroll* scroll = list_of(session);
    const kit::ScrollArea& area = scene.list_scroll;
    if (scroll == nullptr || area.limit <= 0)
        return false;
    const int32_t was = list_offset(session, scene);
    scroll->held = true;
    scroll->offset = std::clamp(offset, int32_t{0}, area.limit);
    return scroll->offset != was;
}

/// Takes a pointer on the step's list while the list scrolls.
///
/// A press on the scroll bar's thumb drags the thumb; a press on the bar
/// beside the thumb moves a page toward the press, then drags. A press on
/// the list where no control takes it drags the list. The press's moves and
/// its release go to the list until it is let go.
///
/// @param[in,out] session the session
/// @param scene the layout
/// @param kind where the finger is
/// @param at the finger, in the screen's points
/// @param[out] redraw true when the list or its bar changed
/// @return true when the list took the pointer
bool list_pointer(
    Session& session, const Scene& scene, PointerKind kind, kit::Point at, bool& redraw
) {
    redraw = false;
    ListScroll* scroll = list_of(session);
    if (scroll == nullptr)
        return false;
    const kit::ScrollArea& area = scene.list_scroll;
    constexpr int32_t kLeastThumb = kit::compact_metrics.least_thumb_height;
    if (scroll->dragging && kind == PointerKind::move) {
        int32_t wanted = scroll->press_offset - (at.y - scroll->press_y);
        if (scroll->by_bar) {
            kit::ScrollArea pressed = area;
            pressed.offset = std::clamp(scroll->press_offset, int32_t{0}, area.limit);
            const int32_t thumb_top = pressed.thumb(kLeastThumb).y + (at.y - scroll->press_y);
            wanted = area.offset_at(thumb_top, kLeastThumb);
        }
        redraw = scroll_list_to(session, scene, wanted);
        return true;
    }
    if (scroll->dragging) {
        redraw = scroll->by_bar;
        scroll->dragging = false;
        scroll->by_bar = false;
        if (kind == PointerKind::up)
            return true;
    }
    if (kind != PointerKind::down || area.limit <= 0)
        return false;
    kit::ScrollArea shown = area;
    shown.offset = list_offset(session, scene);
    if (kit::contains(area.hit, at)) {
        const kit::Rect thumb = shown.thumb(kLeastThumb);
        if (at.y < thumb.y)
            std::ignore = scroll_list_to(session, scene, shown.offset - area.page_step);
        else if (at.y >= thumb.y + thumb.height)
            std::ignore = scroll_list_to(session, scene, shown.offset + area.page_step);
        scroll->dragging = true;
        scroll->by_bar = true;
        scroll->press_y = at.y;
        scroll->press_offset = list_offset(session, scene);
        redraw = true;
        return true;
    }
    if (kit::contains(area.view, at) && kit::hit(scene.list, at) == kit::no_control) {
        scroll->dragging = true;
        scroll->by_bar = false;
        scroll->press_y = at.y;
        scroll->press_offset = shown.offset;
        return true;
    }
    return false;
}

/// Lets the game step's list follow a place again, from where it is now, so
/// it moves no more than it must to show that place.
///
/// @param[in,out] session the session
/// @param scene the layout the list is in now
void follow_places(Session& session, const Scene& scene) noexcept {
    session.source_list.offset = scene.list_scroll.offset;
    session.source_list.held = false;
}

/// Lets the game step's list follow again once the focus moves onto one of
/// its rows.
///
/// @param[in,out] session the session
/// @param scene the layout the list is in now
/// @param was the control the focus was on before
void follow_focused_place(Session& session, const Scene& scene, kit::ControlId was) noexcept {
    const kit::ControlId now = session.interaction.focused;
    const kit::Control* control = kit::control_of(scene.list, now);
    if (session.model.step == Step::game && now != was && control != nullptr &&
        control->clip.width > 0)
        follow_places(session, scene);
}

/// What Back, Escape and a controller's B ask for.
///
/// @param model the model
/// @return back on the game, online and buttons steps; quit on an install's
/// game step, which has none before it; none on the copying step and on the
/// first step of the other walks
Ask back_ask(const Model& model) noexcept {
    if (model.step == Step::copying)
        return Ask::none;
    if (step_before(model.step, model.walk))
        return Ask::back;
    return model.walk == Walk::install ? Ask::quit : Ask::none;
}

/// What a control asks for.
///
/// @param[in,out] session the session
/// @param scene the layout
/// @param id the control
/// @return what the setup did
Outcome activate(Session& session, const Scene& scene, kit::ControlId id) {
    Outcome outcome;
    const kit::Control* control = kit::control_of(scene.list, id);
    if (control == nullptr || !control->enabled)
        return outcome;
    switch (id) {
    case skip_id:
        outcome.ask = leave_ask(session.model.leave);
        return outcome;
    case back_id:
        outcome.ask = back_ask(session.model);
        return outcome;
    case next_id:
    case start_id:
        if (session.model.step == Step::copying && session.model.copy.running &&
            !session.model.copy.checked)
            outcome.ask = Ask::pause_copy;
        else if (session.model.step == Step::copying && copy_failed(session.model.copy))
            outcome.ask = Ask::cancel_copy;
        else
            outcome.ask = Ask::advance;
        return outcome;
    case locate_id:
    case second_locate_id:
        outcome.ask = Ask::locate;
        outcome.index = id == locate_id ? 0 : 1;
        return outcome;
    case changed_choose_id:
        outcome.ask = Ask::cancel_copy;
        return outcome;
    case changed_leave_id:
        outcome.ask = leave_ask(session.model.leave);
        return outcome;
    case check_id:
    case check_id + 1:
    case check_id + 2:
        outcome.ask = Ask::answer_check;
        outcome.index = id - check_id;
        return outcome;
    case on_id:
        session.model.online_on = true;
        session.interaction.focused = on_id;
        outcome.ask = Ask::choose_on;
        outcome.redraw = true;
        return outcome;
    case off_id:
        session.model.online_on = false;
        session.interaction.focused = off_id;
        outcome.ask = Ask::choose_off;
        outcome.redraw = true;
        return outcome;
    case cancel_id:
        outcome.ask = Ask::cancel_download;
        return outcome;
    case retry_id:
        outcome.ask = Ask::retry_download;
        return outcome;
    case previous_id:
        if (step_carousel(session.carousel, false)) {
            follow_chosen(session);
            outcome.redraw = true;
        }
        return outcome;
    case next_card_id:
        if (step_carousel(session.carousel, true)) {
            follow_chosen(session);
            outcome.redraw = true;
        }
        return outcome;
    default:
        break;
    }
    const auto games = static_cast<int32_t>(session.model.games.size());
    if (id >= way_id) {
        const int32_t way = id - way_id;
        if (way >= games * ways_count)
            return outcome;
        session.interaction.focused = id;
        outcome.ask = Ask::choose_how;
        outcome.index = way / ways_count;
        outcome.how = static_cast<How>(way % ways_count);
        outcome.redraw = true;
        return outcome;
    }
    if (id >= tick_id && id < tick_id + games) {
        GameOffer& offer = session.model.games[static_cast<std::size_t>(id - tick_id)];
        tick(offer, !offer.ticked);
        session.interaction.focused = id;
        follow_places(session, scene);
        outcome.ask = Ask::tick_game;
        outcome.index = id - tick_id;
        outcome.redraw = true;
        return outcome;
    }
    if (id >= source_id) {
        const PlaceSpot spot = place_at(session.model, id - source_id);
        if (spot.index < 0)
            return outcome;
        // The list follows the place chosen, even after the player scrolled it.
        if (session.source_list.held)
            outcome.redraw = true;
        follow_places(session, scene);
        GameOffer& offer = session.model.games[spot.game];
        if (offer.source != spot.index) {
            offer.source = spot.index;
            session.interaction.focused = id;
            outcome.redraw = true;
        }
        return outcome;
    }
    if (id >= card_id && id < source_id) {
        const int32_t index = id - card_id;
        if (index < 0 || index >= session.carousel.count)
            return outcome;
        if (index != session.carousel.selected) {
            kit::carousel_go(session.carousel, index);
            follow_chosen(session);
            outcome.redraw = true;
            return outcome;
        }
        if (!download_busy(session.model)) {
            outcome.ask = Ask::pick;
            outcome.index = index;
        }
        return outcome;
    }
    return outcome;
}

/// Dims the layer except the two OA buttons, and rings each one. The dark
/// follows the buttons' rounded corners, so nothing of the menu behind them
/// is lit with them.
///
/// @param canvas where it is drawn
/// @param layer the rectangle that dims
/// @param library the Library button; empty lights none
/// @param settings the Settings button; empty lights none
void dim_around(
    const kit::Canvas& canvas, const kit::Rect& layer, kit::Rect library, kit::Rect settings
) {
    if (layer.width <= 0 || layer.height <= 0)
        return;
    const kit::Rect holes[] = {library, settings};
    std::vector<int32_t> rows;
    rows.push_back(layer.y);
    rows.push_back(layer.y + layer.height);
    for (const kit::Rect& hole : holes) {
        const kit::Rect shared = kit::intersect(hole, layer);
        if (shared.width <= 0 || shared.height <= 0)
            continue;
        rows.push_back(shared.y);
        rows.push_back(shared.y + shared.height);
    }
    std::sort(rows.begin(), rows.end());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());

    struct Span {
        int32_t begin{};
        int32_t end{};
    };

    for (std::size_t row_at = 0; row_at + 1 < rows.size(); ++row_at) {
        const int32_t top = rows[row_at];
        const int32_t bottom = rows[row_at + 1];
        if (bottom <= top)
            continue;
        std::vector<Span> open;
        for (const kit::Rect& hole : holes) {
            if (hole.width <= 0 || hole.height <= 0)
                continue;
            if (hole.y >= bottom || hole.y + hole.height <= top)
                continue;
            const int32_t left = std::max(hole.x, layer.x);
            const int32_t right = std::min(hole.x + hole.width, layer.x + layer.width);
            if (right > left)
                open.push_back(Span{left, right});
        }
        std::sort(open.begin(), open.end(), [](const Span& left, const Span& right) {
            return left.begin < right.begin;
        });
        std::vector<Span> merged;
        for (const Span& span : open) {
            if (merged.empty() || span.begin > merged.back().end)
                merged.push_back(span);
            else
                merged.back().end = std::max(merged.back().end, span.end);
        }
        int32_t cursor = layer.x;
        const int32_t limit = layer.x + layer.width;
        for (const Span& span : merged) {
            if (span.begin > cursor) {
                kit::blend_rect(
                    canvas,
                    {cursor, top, span.begin - cursor, bottom - top},
                    kit::colour::backdrop,
                    kit::spotlight_opacity
                );
            }
            cursor = std::max(cursor, span.end);
        }
        if (cursor < limit) {
            kit::blend_rect(
                canvas,
                {cursor, top, limit - cursor, bottom - top},
                kit::colour::backdrop,
                kit::spotlight_opacity
            );
        }
    }
    for (const kit::Rect& hole : holes) {
        if (hole.width <= 0 || hole.height <= 0)
            continue;
        const int32_t radius =
            (std::min(hole.width, hole.height) * kit::menu_icon_corner_256 + 128) / 256;
        kit::blend_outside_corners(
            canvas, hole, radius, kit::colour::backdrop, kit::spotlight_opacity
        );
        kit::ring_corner_rect(
            canvas, spot_ring(hole), radius + spot_gap, spot_thickness, kit::colour::spot_ring
        );
    }
}

/// True when the copy has been checked, matches, and is not still running.
bool copy_is_clear(const CopyView& copy) noexcept {
    if (!copy.checked || copy.running || copy.hashing || copy.paused || copy.verdict.empty())
        return false;
    for (const CopyBundle& bundle : copy.bundles) {
        if (bundle.phase == CopyPhase::differ)
            return false;
    }
    return true;
}

/// Takes a key with the focus where the ring shows it.
///
/// @param[in,out] session the session
/// @param scene the layout
/// @param pressed the key
/// @return what the setup did
Outcome take_key(Session& session, const Scene& scene, kit::Key pressed) {
    if (pressed != kit::Key::escape)
        kit::show_ring_for_key(session.interaction);
    Outcome outcome;
    if (stop_copy_continue(session))
        outcome.redraw = true;
    // On the last step both keys finish the walk. Return on another button
    // presses that button.
    const bool on_other =
        session.interaction.focused == back_id || session.interaction.focused == skip_id;
    if (session.model.step == Step::buttons &&
        (pressed == kit::Key::escape || (pressed == kit::Key::enter && !on_other))) {
        outcome.ask = Ask::advance;
        return outcome;
    }
    // A list that does not fit scrolls under the paging keys, and on the
    // copying step, whose list holds no control, under Up and Down too.
    if (list_of(session) != nullptr && scene.list_scroll.limit > 0) {
        const kit::ScrollArea& area = scene.list_scroll;
        const bool copying = session.model.step == Step::copying;
        const int32_t now = list_offset(session, scene);
        bool scrolls = true;
        int32_t wanted = now;
        if (pressed == kit::Key::page_up)
            wanted = now - area.page_step;
        else if (pressed == kit::Key::page_down)
            wanted = now + area.page_step;
        else if (pressed == kit::Key::home)
            wanted = 0;
        else if (pressed == kit::Key::end)
            wanted = area.limit;
        else if (copying && pressed == kit::Key::up)
            wanted = now - list_step;
        else if (copying && pressed == kit::Key::down)
            wanted = now + list_step;
        else
            scrolls = false;
        if (scrolls) {
            if (scroll_list_to(session, scene, wanted))
                outcome.redraw = true;
            return outcome;
        }
    }
    if (pressed == kit::Key::escape) {
        if (session.model.step == Step::copying && !session.model.copy.checked)
            outcome.ask = Ask::cancel_copy;
        else
            outcome.ask = back_ask(session.model);
        return outcome;
    }
    if (session.model.step == Step::game &&
        (pressed == kit::Key::up || pressed == kit::Key::down || pressed == kit::Key::left ||
         pressed == kit::Key::right)) {
        // The arrows choose among one game's places while the focus is there.
        const kit::ControlId at = session.interaction.focused;
        const PlaceSpot spot =
            at >= source_id && at < way_id ? place_at(session.model, at - source_id) : PlaceSpot{};
        if (spot.index >= 0) {
            const GameOffer& offer = session.model.games[spot.game];
            const auto count = static_cast<int32_t>(offer.sources.size());
            const int32_t next = kit::choice_step(std::max(offer.source, 0), count, pressed);
            if (next != offer.source)
                return activate(
                    session, scene, source_id + first_row(session.model, spot.game) + next
                );
        }
    }
    const kit::ControlId focused = session.interaction.focused;
    // On a card, Left and Right still turn the carousel and
    // the focus follows the card that comes to the middle. The grid does
    // not wrap, and the carousel does.
    const bool on_card = focused >= card_id && focused < source_id;
    if (session.model.step == Step::language && on_card &&
        (pressed == kit::Key::left || pressed == kit::Key::right)) {
        if (step_carousel(session.carousel, pressed == kit::Key::right)) {
            follow_chosen(session);
            outcome.redraw = true;
        }
        return outcome;
    }
    const bool on_choice = focused == on_id || focused == off_id;
    if (session.model.step == Step::online && on_choice &&
        (pressed == kit::Key::up || pressed == kit::Key::down || pressed == kit::Key::left ||
         pressed == kit::Key::right)) {
        const int32_t index = session.model.online_on ? 0 : 1;
        const int32_t next = kit::choice_step(index, 2, pressed);
        if (next != index)
            return activate(session, scene, next == 0 ? on_id : off_id);
    }
    const kit::KeyOutcome taken = kit::key(session.interaction, scene.list, pressed);
    if (taken.result == kit::KeyResult::cancel) {
        if (session.model.step == Step::copying && !session.model.copy.checked)
            outcome.ask = Ask::cancel_copy;
        else
            outcome.ask = back_ask(session.model);
        return outcome;
    }
    if (taken.result == kit::KeyResult::redraw) {
        follow_focused_place(session, scene, focused);
        outcome.redraw = true;
        return outcome;
    }
    if (taken.result == kit::KeyResult::to_control) {
        if (pressed == kit::Key::left || pressed == kit::Key::right) {
            if (session.model.step == Step::language &&
                step_carousel(session.carousel, pressed == kit::Key::right)) {
                follow_chosen(session);
                outcome.redraw = true;
            }
            return outcome;
        }
        return activate(session, scene, taken.control);
    }
    if (taken.result == kit::KeyResult::accept)
        return activate(session, scene, session.interaction.focused);
    return outcome;
}

} // namespace

int32_t setup_scale_percent(
    int32_t room_width, int32_t room_height, int32_t least_percent, bool fractional
) noexcept {
    constexpr int64_t kWhole = 100;
    const int64_t across =
        int64_t{std::max(room_width, int32_t{0})} * kWhole / int64_t{setup_room.x};
    const int64_t down =
        int64_t{std::max(room_height, int32_t{0})} * kWhole / int64_t{setup_room.y};
    int64_t fitted = std::min(across, down);
    if (!fractional)
        fitted = fitted / kWhole * kWhole;
    const int64_t least = std::max(int64_t{least_percent}, kWhole);
    return static_cast<int32_t>(std::max(fitted, least));
}

kit::Frame setup_frame(
    int32_t room_width, int32_t room_height, int32_t least_percent, bool fractional
) noexcept {
    kit::Viewport room;
    room.width = std::max(room_width, int32_t{0});
    room.height = std::max(room_height, int32_t{0});
    room.scale_percent = setup_scale_percent(room.width, room.height, least_percent, fractional);
    return kit::frame_of(room);
}

kit::Frame setup_frame(const kit::Viewport& canvas, int32_t interface_percent) noexcept {
    const int32_t layer = std::max(canvas.scale_percent, int32_t{100});
    kit::Viewport room;
    room.width = std::max(canvas.width - canvas.safe.left - canvas.safe.right, int32_t{0});
    room.height = std::max(canvas.height - canvas.safe.top - canvas.safe.bottom, int32_t{0});
    room.scale_percent = layer;
    if (interface_percent > 0)
        return kit::frame_of(room);
    const bool fractional = interface_percent == kit::auto_with_fraction_percent;
    return setup_frame(room.width, room.height, layer, fractional);
}

std::string size_words(uint64_t bytes) {
    return game_files::size_text(bytes, true);
}

std::string copy_progress_text(const CopyView& copy) {
    if (copy.opening || (copy.running && copy.overall.empty()))
        return filled("Opening {place}…", {{"place", copy.from}});
    return copy.overall;
}

bool moves_by_itself(const Session& session) noexcept {
    const CopyView& copy = session.model.copy;
    return session.model.step == Step::copying && copy.opening && !copy.paused;
}

void tick(Session& session, uint32_t dt_ms) noexcept {
    kit::carousel_tick(session.carousel, dt_ms);
    if (session.model.step != Step::copying || moves_by_itself(session))
        session.pulse_ms += dt_ms;
    if (session.model.step != Step::copying || session.copy_continue_stopped)
        return;
    const CopyView& copy = session.model.copy;
    if (copy.running || copy.hashing)
        session.copy_continue_armed = true;
    if (!copy_is_clear(copy)) {
        session.copy_continue_ms = -1;
        return;
    }
    if (!session.copy_continue_armed)
        return;
    if (session.copy_continue_ms < 0) {
        session.copy_continue_ms = copy_continue_wait_ms;
        return;
    }
    const uint32_t left = static_cast<uint32_t>(session.copy_continue_ms);
    const uint32_t gap = dt_ms > left ? left : dt_ms;
    session.copy_continue_ms -= static_cast<int32_t>(gap);
}

bool stop_copy_continue(Session& session) noexcept {
    if (session.model.step != Step::copying || session.copy_continue_ms < 0)
        return false;
    session.copy_continue_stopped = true;
    session.copy_continue_ms = -1;
    return true;
}

void reset_copy_continue(Session& session) noexcept {
    session.copy_continue_ms = -1;
    session.copy_continue_armed = false;
    session.copy_continue_stopped = false;
    session.copy_list = {};
}

void ensure_focus(Session& session, const kit::DisplayList& list, bool show) {
    kit::Interaction& interaction = session.interaction;
    const kit::ControlId opening = opening_target(session);
    if (session.focus_ready && kit::control_of(list, interaction.focused) != nullptr) {
        // However the carousel moved, a focus on a card is on the chosen one.
        const kit::ControlId was = interaction.focused;
        if (follow_chosen(session) && kit::control_of(list, interaction.focused) == nullptr)
            interaction.focused = was;
        // A control switched off under the focus gives it to what the step does next.
        if (!takes_press(list, interaction.focused) && takes_press(list, opening))
            interaction.focused = opening;
        return;
    }
    session.focus_ready = true;
    interaction.focused = opening;
    if (kit::control_of(list, opening) == nullptr && !list.tab_order.empty())
        interaction.focused = list.tab_order.front();
    interaction.focus_shown =
        show || session.by_keys || opening == check_id || opening == changed_choose_id;
    if (interaction.focus_shown)
        interaction.pointer_hid_ring = false;
}

Scene lay_out(const Session& session, const kit::Frame& frame, const kit::Fonts* fonts) {
    Scene scene;
    scene.width = frame.area.width;
    scene.height = frame.area.height;
    if (frame.area.width <= 0 || frame.area.height <= 0)
        return scene;
    switch (session.model.step) {
    case Step::language:
        lay_language(scene, session, frame, fonts);
        break;
    case Step::game:
        lay_game(scene, session, frame, fonts);
        break;
    case Step::copying:
        lay_copying(scene, session, frame, fonts);
        break;
    case Step::online:
        lay_online(scene, session, frame, fonts);
        break;
    case Step::buttons:
        lay_buttons(scene, session, frame, fonts);
        break;
    }
    pass_over_disabled(scene.list);
    return scene;
}

Outcome pointer(
    Session& session,
    const Scene& scene,
    PointerKind kind,
    kit::Point at,
    int32_t finger_reach,
    uint8_t clicks
) {
    Outcome outcome;
    if (kind != PointerKind::move)
        session.by_keys = false;
    const bool stopped = kind != PointerKind::move && stop_copy_continue(session);
    bool list_moved = false;
    if (list_pointer(session, scene, kind, at, list_moved)) {
        outcome.redraw = list_moved || stopped;
        return outcome;
    }
    if (session.model.step == Step::language && !scene.places.empty()) {
        const kit::PointerPhase phase = kind == PointerKind::move   ? kit::PointerPhase::move
                                        : kind == PointerKind::down ? kit::PointerPhase::down
                                                                    : kit::PointerPhase::up;
        // Arrows are ordinary controls, so a press on either end wraps. The
        // carousel's own arrow handling stops at the first and last card.
        const kit::CarouselEvent event = kit::carousel_pointer(
            session.carousel, scene.places, {}, {}, session.drag, phase, at, clicks
        );
        if (kind == PointerKind::up && event != kit::CarouselEvent::none) {
            std::ignore = kit::pointer_up(session.interaction, scene.list, at);
            follow_chosen(session);
            outcome.redraw = true;
            if (event == kit::CarouselEvent::picked && !download_busy(session.model)) {
                outcome.ask = Ask::pick;
                outcome.index = session.carousel.selected;
            }
            return outcome;
        }
    }
    kit::PointerOutcome pressed{};
    switch (kind) {
    case PointerKind::move:
        pressed = kit::pointer_move(session.interaction, scene.list, at);
        break;
    case PointerKind::down:
        pressed = finger_reach > 0
                      ? kit::finger_down(session.interaction, scene.list, at, finger_reach)
                      : kit::pointer_down(session.interaction, scene.list, at);
        break;
    case PointerKind::up:
        pressed = kit::pointer_up(session.interaction, scene.list, at);
        break;
    }
    if (pressed.result == kit::PointerResult::activated)
        return activate(session, scene, pressed.control);
    if (pressed.result == kit::PointerResult::redraw || stopped)
        outcome.redraw = true;
    return outcome;
}

Outcome key(Session& session, const Scene& scene, kit::Key pressed) {
    session.by_keys = true;
    if (scene.question.width > 0) {
        // Only the question's buttons are in the list. Keep the underlying
        // setup step and its shortcuts out of the answer.
        const auto taken = kit::question_control_key(session.interaction, scene.list, pressed);
        if (taken.result == kit::KeyResult::to_control)
            return activate(session, scene, taken.control);
        Outcome outcome;
        outcome.redraw = taken.result == kit::KeyResult::redraw;
        return outcome;
    }
    // Escape and the screen's own keys act on the step, not on the focus.
    if (pressed == kit::Key::escape || pressed == kit::Key::yes || pressed == kit::Key::no ||
        pressed == kit::Key::info)
        return take_key(session, scene, pressed);
    kit::Interaction& interaction = session.interaction;
    const bool hidden = !interaction.focus_shown;
    if (hidden) {
        interaction.focus_shown = true;
        interaction.pointer_hid_ring = false;
        // The first Tab shows where the focus is, and the next one moves it.
        if (pressed == kit::Key::tab || pressed == kit::Key::back_tab) {
            stop_copy_continue(session);
            Outcome shown;
            shown.redraw = true;
            return shown;
        }
        const bool acts = pressed == kit::Key::enter || pressed == kit::Key::space;
        const bool turns = session.model.step == Step::language &&
                           (pressed == kit::Key::left || pressed == kit::Key::right);
        if (acts && takes_press(scene.list, opening_target(session)))
            interaction.focused = opening_target(session);
        else if (turns && chosen_card(session) >= 0)
            interaction.focused = card_id + chosen_card(session);
    }
    // Return on a choice that is already made goes on, as Next does.
    if (pressed == kit::Key::enter && on_made_choice(session) && takes_press(scene.list, next_id)) {
        Outcome onward = activate(session, scene, next_id);
        onward.redraw = onward.redraw || hidden;
        return onward;
    }
    Outcome outcome = take_key(session, scene, pressed);
    // The kit hides the ring on Return. Here the next key goes on from it.
    interaction.focus_shown = true;
    outcome.redraw = outcome.redraw || hidden;
    return outcome;
}

Outcome wheel(Session& session, const Scene& scene, float notches) {
    Outcome outcome;
    if (notches != 0.F && stop_copy_continue(session))
        outcome.redraw = true;
    if (ListScroll* scroll = list_of(session); scroll != nullptr) {
        const kit::ScrollArea& area = scene.list_scroll;
        if (area.limit > 0 && notches != 0.F) {
            const int32_t wanted = kit::wheel_offset(
                scroll->wheel, notches, list_step, list_offset(session, scene), area.limit
            );
            if (scroll_list_to(session, scene, wanted))
                outcome.redraw = true;
        }
        return outcome;
    }
    if (session.model.step != Step::language || session.carousel.count <= 1 || notches == 0.F)
        return outcome;
    // A turn away from the player is the previous card. One card does not move.
    if (step_carousel(session.carousel, notches < 0.F)) {
        follow_chosen(session);
        outcome.redraw = true;
    }
    return outcome;
}

void draw(const kit::Canvas& canvas, const Scene& scene, const Session& session) {
    kit::DisplayList list = scene.list;
    kit::mark_states(list, session.interaction);
    kit::DisplayList question = scene.question_list;
    kit::mark_states(question, session.interaction);
    const bool asking = scene.question.width > 0 && scene.question.height > 0;
    if (kit::focus_ring_visible(session.interaction)) {
        // A control that takes no press just now is ringed once it does.
        const kit::Control* control = kit::control_of(list, session.interaction.focused);
        if (control != nullptr && control->enabled) {
            if (asking) {
                // The question's buttons are ringed on the question.
                kit::add_focus_ring(
                    question,
                    {control->rect.x - scene.question.x,
                     control->rect.y - scene.question.y,
                     control->rect.width,
                     control->rect.height},
                    true
                );
            } else {
                // A row of a list that scrolls rings only the part in view.
                const kit::Rect clip = control->clip;
                kit::add_focus_ring(list, control->rect, true);
                list.items.back().clip = clip;
            }
        }
    }
    if (session.model.step == Step::buttons) {
        dim_around(
            canvas,
            {0, 0, scene.width, scene.height},
            session.model.library_button,
            session.model.settings_button
        );
    }
    // A question over the step is drawn last, over the step's title too.
    kit::DisplayList over;
    if (scene.over_from > 0 && scene.over_from <= list.items.size()) {
        over.items.assign(
            list.items.begin() + static_cast<std::ptrdiff_t>(scene.over_from), list.items.end()
        );
        list.items.resize(scene.over_from);
    }
    kit::paint(canvas, list);
    if (!scene.title_text.empty() && scene.title.width > 0 && scene.title.height > 0)
        kit::draw_prominent_line(canvas, scene.title_text, scene.title, kit::colour::text);
    if (scene.sample)
        draw_sample(canvas, scene.well_inset, session.model, scene.sample_class);
    kit::paint(canvas, over);
    if (!asking)
        return;
    const kit::Canvas box = kit::placed_at(canvas, {scene.question.x, scene.question.y});
    kit::paint(box, question);
    if (!scene.code_text.empty())
        kit::draw_prominent_line(box, scene.code_text, scene.code, kit::colour::accent);
}

kit::Question changed_question(const Model& model, kit::SizeClass size_class) {
    kit::Question question;
    question.word = "changed-install";
    question.size_class = size_class;
    question.title = show("Your Total Annihilation has been changed");
    question.paragraphs.push_back(
        {show(
             "Some of its files are not the size they are in Total Annihilation 3.1c and its "
             "expansions. A mod or another program may have changed them."
         ),
         false}
    );
    const std::vector<ChangedFile>& changed = model.copy.changed;
    const std::size_t named =
        changed.size() > changed_files_shown ? changed_files_shown - 1 : changed.size();
    for (std::size_t at = 0; at < named; ++at) {
        const ChangedFile& file = changed[at];
        question.paragraphs.push_back(
            {filled(
                 "{file}, from {bundle}, is {size} bytes. It should be {expected}.",
                 {{"file", file.name},
                  {"bundle", show(file.bundle)},
                  {"size", std::to_string(file.size)},
                  {"expected", std::to_string(file.expected)}}
             ),
             false}
        );
    }
    if (named < changed.size()) {
        question.paragraphs.push_back(
            {filled(
                 "And {n} more; the log has them all.",
                 {{"n", std::to_string(changed.size() - named)}}
             ),
             false}
        );
    }
    question.paragraphs.push_back(
        {show(
             "Open Annihilation needs a fresh Total Annihilation install, without mods, to set up "
             "its copy. Nothing has been copied. Choose another place to copy from."
         ),
         false}
    );
    question.buttons.push_back({show("Choose another place"), true, "choose"});
    const std::string_view leave = leave_word(model.leave);
    question.buttons.push_back({show(leave), false, tag_word(leave)});
    question.cancel_button = 0;
    question.primary_button = 0;
    question.marked = 0;
    return question;
}

} // namespace oa::ui::first_run
