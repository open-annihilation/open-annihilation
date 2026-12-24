// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The first-run setup over the main menu. A player who already has the game
// sees language, online features, then the OA buttons. A start that copied
// the game on the way in continues that walk at online features, then the
// buttons. --check-first-run walks all five steps here, including the game
// and the copy. The screen asks; this file applies the answer and writes
// the preference when the player finishes or skips. Quit does not.

#include "oa_layer.hpp"
#include "render_run.hpp"
#include "engine_settings_menu_host.hpp"
#include "game_locate.hpp"
#include "engine_settings_state.hpp"
#include "language_state.hpp"

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/language_cards.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/app/update/check.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/runtime.hpp"
#include "oa/app/setup_before_game.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_state/app_modes.hpp"
#include "oa/ui/oa_layer/first_run_screen.hpp"
#include "oa/platform/text_font.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace first_run = oa::ui::first_run;
namespace languages = oa::data::languages;
namespace settings = oa::ui::engine_settings;
namespace frontend_state = oa::ui::frontend_state;
namespace kit = oa::ui::kit;
namespace text_font = oa::platform::text_font;
using oa::ui::oa_layer::first_run_screen_name;
using oa::ui::oa_layer::FirstRunScreen;

/// Names the fonts a centred language adds so the welcome can draw words the
/// game font has no glyph for. Empty puts that stack back to the language in use.
void note_first_run_preview_fonts(std::vector<PackFontFile> fonts);

/// Settled main-menu frames before the setup opens on its own.
constexpr uint32_t kMenuFrames = 2;

/// Applies what the setup asks and decides when it shows.
class FirstRunHost {
  public:

    /// Logs the gate, opens the setup when it should, and keeps an open one current.
    ///
    /// @param runtime the runtime
    static void tell(Runtime& runtime);

    /// Opens one step for a stage line. A token that is not a step does nothing.
    ///
    /// @param runtime the runtime
    /// @param token language, online or buttons
    /// @return false when the token is not a step
    static bool open_staged(Runtime& runtime, std::string_view token);

    /// Writes the finished preference.
    ///
    /// @param runtime the runtime
    static void finish(Runtime& runtime);

    /// Applies Turn on or Not now.
    ///
    /// @param runtime the runtime
    /// @param online_on Turn on online features is chosen
    static void apply_online(Runtime& runtime, bool online_on);

    /// Switches to a built-in or installed language, or queues a pack.
    ///
    /// @param runtime the runtime
    /// @param session the setup
    /// @param index the card
    static void pick(Runtime& runtime, first_run::Session& session, int32_t index);

    /// Cancels the selected pack's download.
    ///
    /// @param runtime the runtime
    /// @param session the setup
    static void cancel_download(Runtime& runtime, const first_run::Session& session);

    /// Tries the selected pack again.
    ///
    /// @param runtime the runtime
    /// @param session the setup
    static void retry_download(Runtime& runtime, const first_run::Session& session);

    /// Logs the step once the screen is on the layer.
    ///
    /// @param runtime the runtime
    /// @param step the step on screen
    static void note_open(Runtime& runtime, first_run::Step step);

    /// Makes the layer's setup screen on a step, with this game's own steps.
    ///
    /// @param runtime the runtime
    /// @param step the step it opens on
    /// @return the screen, to be pushed on the runtime's layer
    static std::unique_ptr<FirstRunScreen> make_screen(Runtime& runtime, first_run::Step step);

    /// Returns the gate's facts.
    static first_run::GateFacts facts_for(const Runtime& runtime, bool sdl_ready);

    /// Returns the registry a check adds to the language packs' own.
    ///
    /// @param runtime the runtime
    /// @return its id; empty for players
    static std::string_view check_registry(const Runtime& runtime) noexcept {
        return runtime.options_.check_first_run ? content::language_check_registry
                                                : std::string_view{};
    }

    /// Tells whether the main menu is the settled screen.
    static bool menu_settled(const Runtime& runtime);

    /// Writes the preferences.
    static void flush(Runtime& runtime);

    /// Remembers a language so the startup notice does not ask about it.
    static void dismiss_notice(Runtime& runtime, std::string_view tag);

    /// Switches the language the game shows, and stores that choice.
    static void switch_language(Runtime& runtime, std::string_view tag);

    /// Queues a pack.
    static void queue_pack(Runtime& runtime, std::string_view tag);

  private:

    class Pages;
};

/// Returns the gate's facts.
///
/// @param runtime the runtime
/// @param sdl_ready the video driver can be read
/// @return the facts
first_run::GateFacts FirstRunHost::facts_for(const Runtime& runtime, bool sdl_ready) {
    first_run::GateFacts facts;
    facts.force = runtime.options_.first_run;
    const auto found = runtime.preference_values_.find(std::string(first_run::preference_key));
    if (found != runtime.preference_values_.end())
        facts.done = settings::language_notice_trim(found->second) == first_run::preference_done;
    facts.headless_check = runtime.options_.headless_check;
    facts.preferences_file = runtime.options_.preferences_file.has_value();
    facts.benchmark = runtime.options_.benchmark_frames.has_value();
    facts.stage = !runtime.options_.stage_file.empty();
    facts.fark = runtime.options_.remote_controlled;
    if (!sdl_ready) {
        facts.unattended = runtime.options_.unattended;
        return facts;
    }
    const char* driver = SDL_GetCurrentVideoDriver();
    if (driver == nullptr)
        driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    const char* ci = SDL_getenv("CI");
    facts.unattended = runtime.options_.unattended ||
                       unattended_environment(
                           ci == nullptr ? std::string_view{} : std::string_view(ci),
                           driver == nullptr ? std::string_view{} : std::string_view(driver)
                       );
    return facts;
}

/// Tells whether the main menu is the settled screen.
///
/// @param runtime the runtime
/// @return true when it is
bool FirstRunHost::menu_settled(const Runtime& runtime) {
    return runtime.screen_ == Screen::main_menu && !runtime.frame_owned_by_package() &&
           runtime.state_.state == frontend_state::state_id::main_menu &&
           runtime.state_.pending_signal != frontend_state::signal_id::multiplayer;
}

/// Writes the preferences, and says so when they cannot be written.
///
/// @param runtime the runtime
void FirstRunHost::flush(Runtime& runtime) {
    runtime.preferences_dirty_ = true;
    try {
        runtime.flush_preferences();
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: the first-run setup was not recorded: " << failure.what()
                  << '\n';
    }
}

namespace {

/// Returns a catalogue phrase as the player reads it.
///
/// @param english the English phrase
/// @return the phrase in the language shown
std::string looked_up(std::string_view english) {
    return std::string(languages::interface_text(english));
}

/// Tells whether two tags match.
///
/// @param left a tag
/// @param right a tag
/// @return true when they match
bool same_tag(std::string_view left, std::string_view right) noexcept {
    return settings::language_notice_same_tag(left, right);
}

} // namespace

/// Remembers a language so the startup notice does not ask about it.
///
/// @param runtime the runtime
/// @param tag the language's tag
void FirstRunHost::dismiss_notice(Runtime& runtime, std::string_view tag) {
    const std::string key(settings::key::language_notice_dismissed);
    const auto found = runtime.preference_values_.find(key);
    const std::string_view stored = found == runtime.preference_values_.end()
                                        ? std::string_view{}
                                        : std::string_view(found->second);
    runtime.preference_values_[key] = settings::language_notice_dismiss_tag(stored, tag);
    flush(runtime);
}

/// Switches the language the game shows, and stores that choice.
///
/// @param runtime the runtime
/// @param tag the language's tag
void FirstRunHost::switch_language(Runtime& runtime, std::string_view tag) {
    runtime.preference_values_[std::string(settings::key::language)] = std::string(tag);
    if (runtime.engine_settings_)
        runtime.engine_settings_->current.language = std::string(tag);
    runtime.set_language_choice(tag);
    flush(runtime);
}

/// Queues a pack. A refusal is kept on the card until a download replaces it.
///
/// @param runtime the runtime
/// @param tag the pack's tag
void FirstRunHost::queue_pack(Runtime& runtime, std::string_view tag) {
    auto& run = runtime.first_run_run_;
    run.download_tag = std::string(tag);
    run.pending_failure.clear();
    run.pending_failure_tag.clear();
    std::string failure;
    if (runtime.download_language(tag, failure))
        return;
    run.pending_failure_tag = std::string(tag);
    run.pending_failure = looked_up(failure);
}

/// What the welcome's own steps show and do over Total Annihilation: the
/// language cards and their downloads, and the copy of the game. The screen
/// itself is the OA layer's (FirstRunScreen).
class FirstRunHost::Pages {
  public:

    /// Makes the steps' content.
    ///
    /// @param runtime the runtime
    explicit Pages(Runtime& runtime) : runtime_(runtime) {}

    /// Takes a previewed language's fonts off both stacks, so a setup
    /// closed while such a language is in the middle leaves only the
    /// language in use. A copy this screen started is stopped, and the
    /// screen is allowed to sleep again.
    ~Pages() {
        let_screen_sleep();
        setup_stop_join();
        if (preview_fonts_tag_.empty())
            return;
        note_first_run_preview_fonts({});
        if (text_font::FontStack* stack = runtime_.oa_layer().smooth_fonts())
            runtime_.use_language_fonts(*stack);
    }

    Pages(const Pages&) = delete;
    Pages& operator=(const Pages&) = delete;

    /// Puts an installed language's font on the smooth stack while that
    /// language is in the middle and is not the one the game shows, so the
    /// step's words can be read. The language itself is not changed. Turning
    /// away puts the stack back to the language in use.
    ///
    /// @param session the setup
    void prepare_preview_fonts(const first_run::Session& session) {
        text_font::FontStack* stack = runtime_.oa_layer().smooth_fonts();
        if (stack == nullptr)
            return;
        std::string tag;
        if (session.model.step == first_run::Step::language && session.carousel.selected >= 0 &&
            static_cast<std::size_t>(session.carousel.selected) < session.model.cards.size()) {
            const first_run::Card& card =
                session.model.cards[static_cast<std::size_t>(session.carousel.selected)];
            const languages::Language* centred = languages::find_by_tag(card.tag);
            if (card.kind == first_run::CardKind::installed && centred != nullptr &&
                languages::playable(*centred) &&
                !same_tag(centred->tag, runtime_.shown_language().tag))
                tag = card.tag;
        }
        const uint64_t generation = runtime_.language_fonts_generation();
        if (preview_fonts_ready_ && tag == preview_fonts_tag_ &&
            generation == preview_fonts_generation_)
            return;
        runtime_.use_language_fonts(*stack);
        std::vector<PackFontFile> preview_faces;
        if (!tag.empty() && runtime_.language_ != nullptr) {
            // The later group wins, as the catalogue adds the engine's texts,
            // then the player's, then a mod's.
            const LoadedLanguagePack* pack = nullptr;
            const Runtime::LanguageState& state = *runtime_.language_;
            for (const auto* group : {&state.engine_packs, &state.player_packs, &state.mod_packs}) {
                for (const auto& loaded : *group) {
                    if (loaded != nullptr && same_tag(loaded->pack.manifest().tag, tag))
                        pack = loaded.get();
                }
            }
            if (pack != nullptr) {
                preview_faces = pack_fonts(*pack);
                for (const PackFontFile& font : preview_faces) {
                    if (!stack->add_face(font.file, font.role))
                        std::cerr << "open-annihilation: the language font "
                                  << path_to_utf8(font.file) << " did not open\n";
                }
            }
        }
        note_first_run_preview_fonts(preview_faces);
        preview_fonts_tag_ = std::move(tag);
        preview_fonts_generation_ = generation;
        preview_fonts_ready_ = true;
    }

    /// Rebuilds the cards, the catalogue note and the Library's count, and
    /// follows a running copy.
    ///
    /// The step and the online choice stay as the player left them. The
    /// carousel follows the language in use only when that language changes.
    ///
    /// @param[in,out] session the setup
    /// @return true when what the step shows changed
    bool fill(first_run::Session& session) {
        bool changed = false;
        if (session.model.step == first_run::Step::copying) {
            first_run::CopyView view;
            if (setup_pull_copy(view)) {
                session.model.copy = std::move(view);
                changed = true;
            }
        }
        if (!runtime_.first_run_run_.download_tag.empty()) {
            const languages::Language* got =
                languages::find_by_tag(runtime_.first_run_run_.download_tag);
            if (got != nullptr && languages::playable(*got)) {
                const std::string tag = runtime_.first_run_run_.download_tag;
                runtime_.first_run_run_.download_tag.clear();
                runtime_.first_run_run_.pending_failure.clear();
                runtime_.first_run_run_.pending_failure_tag.clear();
                FirstRunHost::switch_language(runtime_, tag);
            }
        }

        const languages::Language& shown = runtime_.shown_language();
        const std::string shown_tag(shown.tag);
        const std::shared_ptr<const content::Snapshot> catalogues =
            runtime_.content_ ? runtime_.content_service().snapshot() : nullptr;
        const std::string_view check = FirstRunHost::check_registry(runtime_);
        const first_run::CatalogueNote note = content::language_catalogue_note(
            catalogues.get(),
            content::language_downloads_on(catalogues.get(), runtime_.preference_values_),
            check
        );
        const auto offered = runtime_.language_ != nullptr
                                 ? offered_packs(runtime_.language_->available)
                                 : std::vector<content::OfferedLanguage>{};
        const auto queue = runtime_.content_ ? runtime_.content_downloads().view()
                                             : std::vector<content::DownloadView>{};
        auto& run = runtime_.first_run_run_;
        const content::LanguageCardFacts facts{
            .shown = shown_tag,
            .offered = offered,
            .queue = queue,
            .check_registry = check,
            .failed_tag = run.pending_failure_tag,
            .failure = run.pending_failure,
            .offline = first_run::packs_offline(note),
        };
        const first_run::Card* const middle = content::centred_language(session);
        const std::string middle_tag = middle != nullptr ? middle->tag : std::string();
        std::vector<first_run::Card> cards = content::cards_in_place(
            session.model.cards, session.carousel.selected, content::language_cards(facts)
        );

        int32_t library_count = 0;
        const kit::OaButtonMark mark = Runtime::EngineSettingsMenuHost::library_mark(runtime_);
        if (mark.corner == kit::OaButtonCorner::count) {
            const auto most = static_cast<std::size_t>(std::numeric_limits<int32_t>::max());
            library_count = mark.count > most ? std::numeric_limits<int32_t>::max()
                                              : static_cast<int32_t>(mark.count);
        }

        changed = changed || note != session.model.catalogue ||
                  library_count != session.model.library_count ||
                  !content::same_language_cards(cards, session.model.cards);
        session.model.cards = std::move(cards);
        session.model.catalogue = note;
        session.model.library_count = library_count;

        std::string current_tag;
        for (const first_run::Card& card : session.model.cards)
            if (card.current)
                current_tag = card.tag;
        const int32_t selected_before = session.carousel.selected;
        if (!selection_set_ || current_tag != bound_tag_) {
            int32_t chosen = 0;
            const auto count = static_cast<int32_t>(session.model.cards.size());
            for (int32_t at = 0; at < count; ++at) {
                if (session.model.cards[static_cast<std::size_t>(at)].current)
                    chosen = at;
            }
            session.carousel.selected = chosen;
            bound_tag_ = current_tag;
            selection_set_ = true;
            first_run::bind(session);
            // The language in use starts in the middle. A later move eases.
            kit::carousel_settle(session.carousel);
        } else {
            // Cards that joined before the middle one move its number, not its place.
            const auto kept =
                std::ranges::find(session.model.cards, middle_tag, &first_run::Card::tag);
            const auto at = static_cast<int32_t>(kept - session.model.cards.begin());
            const bool moved = kept != session.model.cards.end() && at != selected_before;
            if (moved)
                session.carousel.selected = at;
            first_run::bind(session);
            if (moved)
                kit::carousel_settle(session.carousel);
        }
        return changed || session.carousel.selected != selected_before;
    }

    /// Does what Continue asks of the language, game and copying steps.
    ///
    /// @param[in,out] session the setup
    /// @return false when the setup stays on the step
    bool leave_step(first_run::Session& session) {
        switch (session.model.step) {
        case first_run::Step::language: {
            if (const first_run::Card* card =
                    content::language_to_store(session, runtime_.preference_values_))
                switch_language(runtime_, card->tag);
            return true;
        }
        case first_run::Step::game:
            return setup_begin_copy(runtime_.user_folder(), session.model.games.front());
        case first_run::Step::copying:
            if (!session.model.copy.checked)
                return false;
            let_screen_sleep();
            return true;
        default:
            return true;
        }
    }

    /// Makes the step the walk moved to ready.
    ///
    /// @param[in,out] session the setup
    /// @param back the walk moved back
    void entered(first_run::Session& session, bool back) {
        if (session.model.step == first_run::Step::copying) {
            if (back) {
                first_run::CopyView view;
                static_cast<void>(setup_pull_copy(view));
                if (!view.bundles.empty() || view.checked)
                    session.model.copy = std::move(view);
                session.model.copy.checked = true;
                session.model.copy.running = false;
                session.model.copy.paused = false;
            }
            first_run::reset_copy_continue(session);
            if (back)
                return;
            session.copy_continue_armed = true;
            if (!copy_woke_screen_) {
                SDL_DisableScreenSaver();
                copy_woke_screen_ = true;
            }
        } else if (
            session.model.step == first_run::Step::game && !back &&
            runtime_.options_.check_first_run
        ) {
            setup_install_check_source(runtime_.user_folder(), session.model);
        }
    }

    /// Does what a control of the language, game or copying step asks.
    ///
    /// @param[in,out] session the setup
    /// @param outcome what the setup asked
    void ask(first_run::Session& session, const first_run::Outcome& outcome) {
        switch (outcome.ask) {
        case first_run::Ask::skip:
        case first_run::Ask::quit:
            if (session.model.step == first_run::Step::copying &&
                (session.model.copy.running || session.model.copy.paused))
                stop_copy(session);
            break;
        case first_run::Ask::pick:
            pick(runtime_, session, outcome.index);
            break;
        case first_run::Ask::cancel_download:
            cancel_download(runtime_, session);
            break;
        case first_run::Ask::retry_download:
            retry_download(runtime_, session);
            break;
        case first_run::Ask::locate:
            if (locate_game(
                    static_cast<GameId>(outcome.index),
                    LocateFor::copy,
                    {.options = &runtime_.options_,
                     .window = runtime_.sdl_.window,
                     .player = runtime_.user_folder(),
                     .offer = &session.model.games[static_cast<std::size_t>(outcome.index)]}
                )
                    .added)
                session.focus_ready = false;
            break;
        case first_run::Ask::pause_copy:
            setup_set_paused(!session.model.copy.paused);
            break;
        case first_run::Ask::cancel_copy:
            stop_copy(session);
            session.model.step = first_run::Step::game;
            first_run::reset_copy_continue(session);
            session.focus_ready = false;
            break;
        default:
            // One game is copied here, so the step asks neither which games
            // nor how.
            break;
        }
    }

  private:

    /// Returns the packs the language list offers, as the cards take them.
    ///
    /// @param available the packs the runtime lists
    /// @return the packs
    static std::vector<content::OfferedLanguage>
    offered_packs(std::span<const Runtime::CatalogueLanguage> available) {
        std::vector<content::OfferedLanguage> offered;
        for (const Runtime::CatalogueLanguage& pack : available)
            offered.push_back(
                {.registry = pack.registry,
                 .tag = pack.entry.tag,
                 .own_name = pack.entry.endonym,
                 .english_name = pack.entry.english_name,
                 .bytes = pack.bytes,
                 .game_fonts = pack.entry.needs == languages::TextNeeds::game_fonts}
            );
        return offered;
    }

    /// Stops the copy that runs or is paused.
    void stop_copy(first_run::Session& session) {
        setup_request_cancel();
        setup_stop_join();
        let_screen_sleep();
        session.model.copy.running = false;
        session.model.copy.paused = false;
    }

    /// Lets the display sleep again after a copy kept it awake.
    void let_screen_sleep() {
        if (copy_woke_screen_)
            SDL_EnableScreenSaver();
        copy_woke_screen_ = false;
    }

    Runtime& runtime_;        ///< the runtime
    bool selection_set_{};    ///< the carousel has been placed on a language
    std::string bound_tag_{}; ///< the language the carousel last followed
    /// The installed language whose font was added for a preview; empty when
    /// the stack holds only the language in use.
    std::string preview_fonts_tag_{};
    uint64_t preview_fonts_generation_{}; ///< the font generation that addition followed
    bool preview_fonts_ready_{};          ///< prepare_preview_fonts has run
    bool copy_woke_screen_{}; ///< this screen asked the display to stay awake for a copy
};

std::unique_ptr<FirstRunScreen> FirstRunHost::make_screen(Runtime& runtime, first_run::Step step) {
    first_run::Model opening;
    opening.step = step;
    opening.online_on = content::online_features_on(runtime.preference_values_);
    // The check walks all five steps on this screen. A staged game or
    // copying step is part of that walk too. Anything else follows the
    // walk this start is on: the welcome, or the setup after a copy.
    if (runtime.options_.check_first_run || step == first_run::Step::game ||
        step == first_run::Step::copying) {
        opening.walk = first_run::Walk::setup;
        // This screen copies the one game the menu belongs to.
        first_run::GameOffer& offer = opening.games.front();
        offer_game(GameId::totala, offer);
        first_run::choose_how(offer, first_run::How::copy);
    } else
        opening.walk = setup_menu_walk();
    // A setup begun before the game was loaded goes on with the system's
    // pointer it began with.
    runtime.first_run_run_.system_pointer = !runtime.options_.check_first_run &&
                                            setup_menu_walk() != first_run::Walk::welcome &&
                                            opening.walk != first_run::Walk::welcome;
    runtime.apply_system_pointer(false);
    // The welcome, including Show again, has a menu to return to, so the
    // left button is Skip. A five-step walk keeps the word the pre-game
    // window chose, or Quit when this is the first start.
    opening.leave =
        opening.walk == first_run::Walk::welcome ? first_run::Leave::skip : setup_menu_leave();
    opening.opened_by_key = opening.walk != first_run::Walk::welcome && setup_menu_by_keys();
    const auto pages = std::make_shared<Pages>(runtime);
    FirstRunScreen::Host host;
    host.choose_online = [&runtime](bool on) { apply_online(runtime, on); };
    host.finish = [&runtime] { finish(runtime); };
    host.fill = [pages](first_run::Session& session) { return pages->fill(session); };
    host.leave_step = [pages](first_run::Session& session) { return pages->leave_step(session); };
    host.entered = [pages](first_run::Session& session, bool back) {
        pages->entered(session, back);
    };
    host.ask = [pages](first_run::Session& session, const first_run::Outcome& outcome) {
        pages->ask(session, outcome);
    };
    host.laid_out = [&runtime](first_run::Step shown) { note_open(runtime, shown); };
    host.prepare_fonts = [pages](const first_run::Session& session) {
        pages->prepare_preview_fonts(session);
    };
    // Leaving without Finish or Skip writes nothing, so the setup returns.
    host.closed = [&runtime] {
        runtime.first_run_run_.opened_logged = false;
        runtime.first_run_run_.opened_step = -1;
        runtime.first_run_run_.system_pointer = false;
        runtime.apply_system_pointer(false);
    };
    return std::make_unique<FirstRunScreen>(
        runtime.oa_layer(), std::move(opening), std::move(host)
    );
}

/// Returns the setup, showing or waiting.
///
/// @param layer the OA layer
/// @return the screen; null when there is none
FirstRunScreen* setup_screen(OaLayer& layer) {
    if (LayerScreen* shown = layer.find(first_run_screen_name))
        return dynamic_cast<FirstRunScreen*>(shown);
    if (LayerScreen* waiting = layer.waiting(first_run_screen_name))
        return dynamic_cast<FirstRunScreen*>(waiting);
    return nullptr;
}

void FirstRunHost::note_open(Runtime& runtime, first_run::Step step) {
    if (runtime.oa_layer_ == nullptr || runtime.oa_layer().find(first_run_screen_name) == nullptr)
        return;
    const int coded = static_cast<int>(step);
    if (runtime.first_run_run_.opened_logged && runtime.first_run_run_.opened_step == coded)
        return;
    runtime.first_run_run_.opened_logged = true;
    runtime.first_run_run_.opened_step = coded;
    std::cout << "first-run: showing step " << first_run::step_token(step) << '\n';
    std::cout.flush();
}

void FirstRunHost::finish(Runtime& runtime) {
    runtime.preference_values_[std::string(first_run::preference_key)] =
        std::string(first_run::preference_done);
    flush(runtime);
    // A --first-run start's menu hum waits for this (Runtime::menu_hum_waits).
    runtime.setup_finished_ = true;
    // Skip setup and Start playing both end the walk. --first-run shows it
    // again, so the movies stay until that return will not happen.
    runtime.play_intro_after_setup();
}

void FirstRunHost::apply_online(Runtime& runtime, bool online_on) {
    content::choose_online_features(runtime.preference_values_, online_on);
    if (online_on) {
        if (runtime.engine_settings_)
            runtime.engine_settings_->current.content_check = settings::ContentCheck::automatically;
        const content::InstallId after =
            content::read_install_id(runtime.preference_values_, content::online_features_registry);
        if (after.state == content::InstallIdState::on)
            runtime.content_install_ids_changed();
        runtime.content_service().set_check_for_updates(content::CheckForUpdates::automatically);
    } else {
        if (runtime.engine_settings_)
            runtime.engine_settings_->current.content_check = settings::ContentCheck::never;
        runtime.content_install_ids_changed();
        runtime.content_service().set_check_for_updates(content::CheckForUpdates::never);
    }
    oa::app::update::write_check_mode(
        runtime.preference_values_,
        online_on ? oa::app::update::CheckMode::automatically : oa::app::update::CheckMode::never
    );
    flush(runtime);
}

void FirstRunHost::pick(Runtime& runtime, first_run::Session& session, int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= session.model.cards.size())
        return;
    const first_run::Card card = session.model.cards[static_cast<std::size_t>(index)];
    const languages::Language* known = languages::find_by_tag(card.tag);
    if (known != nullptr && languages::playable(*known)) {
        switch_language(runtime, card.tag);
        return;
    }
    dismiss_notice(runtime, card.tag);
    queue_pack(runtime, card.tag);
}

void FirstRunHost::cancel_download(Runtime& runtime, const first_run::Session& session) {
    if (runtime.content_)
        content::cancel_language_download(
            runtime.content_downloads(), session, check_registry(runtime)
        );
}

void FirstRunHost::retry_download(Runtime& runtime, const first_run::Session& session) {
    const first_run::Card* const card = content::centred_language(session);
    if (card == nullptr)
        return;
    const std::string tag = card->tag;
    runtime.first_run_run_.pending_failure.clear();
    runtime.first_run_run_.pending_failure_tag.clear();
    runtime.first_run_run_.download_tag = tag;
    if (!runtime.content_ || !content::retry_language_download(
                                 runtime.content_downloads(), session, check_registry(runtime)
                             ))
        queue_pack(runtime, tag);
}

void FirstRunHost::tell(Runtime& runtime) {
    runtime.play_intro_after_setup();
    runtime.log_first_run_gate(true);
    if (runtime.oa_layer_ == nullptr)
        return;
    OaLayer& layer = runtime.oa_layer();
    const first_run::Hold hold = first_run::decide(facts_for(runtime, true));
    if (FirstRunScreen* screen = setup_screen(layer)) {
        if (!runtime.first_run_run_.staged && hold != first_run::Hold::show) {
            layer.close(screen);
            return;
        }
        screen->refresh();
        FirstRunHost::note_open(runtime, screen->step());
        return;
    }
    if (runtime.first_run_run_.staged)
        return;
    if (hold != first_run::Hold::show) {
        runtime.first_run_run_.main_menu_frames = 0;
        return;
    }
    if (!menu_settled(runtime)) {
        runtime.first_run_run_.main_menu_frames = 0;
        return;
    }
    if (++runtime.first_run_run_.main_menu_frames < kMenuFrames ||
        oa::ui::frontend_dialogs::dialog_count() != 0 ||
        runtime.engine_settings_dialog() != nullptr || runtime.engine_settings_fonts() == nullptr)
        return;
    const first_run::Step opening =
        runtime.options_.check_first_run ? first_run::Step::language : setup_menu_step();
    layer.show_when_free(FirstRunHost::make_screen(runtime, opening));
    if (FirstRunScreen* opened = dynamic_cast<FirstRunScreen*>(layer.find(first_run_screen_name)))
        FirstRunHost::note_open(runtime, opened->step());
}

bool FirstRunHost::open_staged(Runtime& runtime, std::string_view token) {
    const std::optional<first_run::Step> step = first_run::step_named(token);
    if (!step)
        return false;
    runtime.first_run_run_.staged = true;
    if (runtime.oa_layer_ == nullptr)
        return true;
    OaLayer& layer = runtime.oa_layer();
    if (FirstRunScreen* screen = setup_screen(layer))
        layer.close(screen);
    layer.push(FirstRunHost::make_screen(runtime, *step));
    FirstRunHost::note_open(runtime, *step);
    return true;
}

void Runtime::tell_first_run() {
    FirstRunHost::tell(*this);
}

void Runtime::play_intro_after_setup() {
    if (!options_.intro_after_setup)
        return;
    // 3.1c plays the logo and the intro before the menu is used, while
    // PlayMovie is set. The setup is that arrival, so the movies wait until
    // the walk will not show again. A switch that skips them plays nothing
    // on this start; that is the same skip a start without the setup uses.
    if (first_run::decide(FirstRunHost::facts_for(*this, true)) == first_run::Hold::show)
        return;
    options_.intro_after_setup = false;
    std::cout << "first-run: done\n" << std::flush;
    RendererHost* host = render_run_ ? render_run_->host : nullptr;
    play_intro_movies(options_, sdl_.window, sdl_.renderer, host, &full_screen_switch_);
}

void Runtime::log_first_run_gate(bool sdl_ready) {
    const first_run::Hold hold = first_run::decide(FirstRunHost::facts_for(*this, sdl_ready));
    const int coded = static_cast<int>(hold);
    if (first_run_run_.gate_logged && first_run_run_.gate_hold == coded)
        return;
    first_run_run_.gate_logged = true;
    first_run_run_.gate_hold = coded;
    if (hold == first_run::Hold::show)
        return;
    std::cout << "first-run: not showing: " << first_run::hold_reason(hold) << '\n';
    std::cout.flush();
}

bool Runtime::first_run_blocks_language_notice() {
    if (oa_layer_ != nullptr && (oa_layer().find(first_run_screen_name) != nullptr ||
                                 oa_layer().waiting(first_run_screen_name) != nullptr))
        return true;
    if (first_run_run_.staged)
        return true;
    return first_run::decide(FirstRunHost::facts_for(*this, true)) == first_run::Hold::show;
}

void Runtime::forget_first_run() {
    preference_values_.erase(std::string(first_run::preference_key));
    preferences_dirty_ = true;
    // SHOW AGAIN is the short welcome: language, online features, the buttons.
    setup_welcome_again();
}

bool Runtime::open_staged_first_run(std::string_view token) {
    return FirstRunHost::open_staged(*this, token);
}

} // namespace oa::app
