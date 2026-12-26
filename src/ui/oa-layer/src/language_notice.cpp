// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The notice that a language is only available as a download, over the
// settled main menu. Download queues that pack. Use English records the
// answer. The controller's Back closes it for this run.

#include "oa/ui/oa_layer/language_notice.hpp"

#include "oa/data/languages.hpp"
#include "oa/platform/locale.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/language_notice.hpp"
#include "oa/ui/kit/question_input.hpp"

#include <exception>
#include <iostream>
#include <utility>

namespace oa::ui::oa_layer {

namespace {

using oa::app::ScreenInputKind;
namespace languages = oa::data::languages;
namespace settings = oa::ui::engine_settings;
namespace content = oa::app::content;
namespace kit = oa::ui::kit;

/// One queued pack for the notice's tag.
struct QueuedPack {
    bool active{};          ///< queued and not failed
    bool failed{};          ///< failed or cancelled
    float fraction{-1.F};   ///< how far it has come, from 0 to 1
    std::string progress{}; ///< "<done> of <size>"
};

/// The screen's name, which its controls' names start with.
constexpr std::string_view kScreenName = "language-notice";
/// The English body when the pack's size is known, around the name and the size.
constexpr std::string_view kSizedEnglish = " is now a separate download (";
/// The rest of that body.
constexpr std::string_view kSizedEnglishTail = "). Until it is installed, the game shows English.";
/// The English body when the size is not known, after the name.
constexpr std::string_view kSizelessEnglish =
    " is now a separate download. Until it is installed, the game shows English.";
/// The English line when a download failed.
constexpr std::string_view kFailedEnglish = "The download failed.";
/// The English line when the pack cannot be downloaded.
constexpr std::string_view kCannotEnglish = "It cannot be downloaded now.";

/// Tells whether two tags match, ignoring ASCII case and reading '_' as '-'.
///
/// @param left a tag
/// @param right a tag
/// @return true when they match
bool same_tag(std::string_view left, std::string_view right) noexcept {
    return settings::language_notice_same_tag(left, right);
}

/// Returns a pattern with its first "%s" replaced by a size.
///
/// @param pattern the pattern
/// @param size the size
/// @return the text
std::string with_size(std::string_view pattern, std::string_view size) {
    std::string text(pattern);
    const auto at = text.find("%s");
    if (at == std::string::npos)
        return text;
    text.replace(at, 2, size);
    return text;
}

/// Returns the preference without leading or trailing spaces.
std::string_view preference(const oa::platform::preferences::Values& values, std::string_view key) {
    const auto found = values.find(std::string(key));
    return found == values.end() ? std::string_view{}
                                 : settings::language_notice_trim(found->second);
}

/// Finds an offer that can be shown in the game's own fonts.
content::OfferedLanguage game_pack(const content::Snapshot* catalogues, std::string_view tag) {
    if (catalogues)
        for (const auto& pack : content::offered_languages(*catalogues))
            if (pack.game_fonts && same_tag(pack.tag, tag))
                return pack;
    return {};
}

/// Reads progress or failure for the pack the notice offers.
QueuedPack
queued_pack(const LanguageNoticeHost& host, std::string_view tag, std::string_view registry) {
    QueuedPack queued;
    const auto items = host.queue();
    // A retry may leave an earlier failure behind.
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        const auto& item = *it;
        if (!same_tag(item.target.key, tag))
            continue;
        if (!registry.empty() && item.target.registry != registry)
            continue;
        if (item.state == content::DownloadState::failed ||
            item.state == content::DownloadState::cancelled) {
            queued.failed = true;
            return queued;
        }
        if (item.state == content::DownloadState::done && host.installed) {
            host.installed(item.item);
            queued.failed = true; // Still missing after installation.
            return queued;
        }
        queued.active = true;
        const uint64_t size = item.target.size;
        if (size == 0 || item.done >= size)
            queued.fraction = item.done >= size && size != 0 ? 1.F : 0.F;
        else
            queued.fraction =
                static_cast<float>(static_cast<double>(item.done) / static_cast<double>(size));
        queued.progress =
            settings::download_size_text(item.done) + " of " + settings::download_size_text(size);
        return queued;
    }
    return queued;
}

/// Builds the two languages' words and the latest state of the pack.
settings::LanguageNotice notice_model(
    const MissingLanguage& wanted,
    const LanguageNoticeHost& host,
    const oa::platform::preferences::Values& values,
    bool refused
) {
    const auto& tag = wanted.tag;
    const languages::Language* known = languages::find_by_tag(tag);
    const languages::PackNotice* lines = languages::pack_notice(tag);
    const auto snapshot = host.catalogues();
    const auto offer = host.offer ? host.offer() : game_pack(snapshot.get(), tag);
    std::string english_name = offer.english_name.empty() ? tag : offer.english_name;
    if (known != nullptr && !known->english_name.empty())
        english_name = std::string(known->english_name);
    std::string title = english_name;
    const std::string_view own_name = known ? known->endonym : std::string_view(offer.own_name);
    if (!own_name.empty() && host.draws(own_name))
        title = std::string(own_name);
    const bool can_download =
        !offer.registry.empty() &&
        content::language_downloads_on(snapshot.get(), values, offer.registry);
    const QueuedPack queued = queued_pack(host, tag, offer.registry);
    const bool failed = !queued.active && (queued.failed || refused);

    settings::LanguageNotice notice;
    notice.tag = tag;
    notice.title = std::move(title);
    if (lines != nullptr) {
        if (!offer.registry.empty())
            notice.own_body =
                with_size(lines->body_sized, settings::download_size_text(offer.bytes));
        else
            notice.own_body = std::string(lines->body);
    }
    if (!offer.registry.empty()) {
        notice.english_body = english_name + std::string(kSizedEnglish) +
                              settings::download_size_text(offer.bytes) +
                              std::string(kSizedEnglishTail);
    } else {
        notice.english_body = english_name + std::string(kSizelessEnglish);
    }
    notice.download_enabled = can_download;
    if (failed) {
        notice.failed = true;
        notice.download_label = lines != nullptr ? std::string(lines->retry) : "Try again";
        notice.status = lines != nullptr ? std::string(lines->failed) + "\n" : std::string();
        notice.status += kFailedEnglish;
        return notice;
    }
    if (queued.active) {
        notice.download_label = lines != nullptr ? std::string(lines->download) : "Download";
        notice.progress = queued.fraction;
        notice.progress_text = queued.progress;
        return notice;
    }
    notice.download_label = lines != nullptr ? std::string(lines->download) : "Download";
    if (!can_download) {
        if (lines != nullptr)
            notice.status = std::string(lines->unavailable) + "\n";
        notice.status += kCannotEnglish;
    }
    return notice;
}

/// The notice on the OA layer, laid out as a question.
class LanguageNoticeScreen final : public LayerScreen {
  public:

    /// Makes the notice for a game at its main menu.
    LanguageNoticeScreen(
        OaLayer& layer, GameScreen menu, MissingLanguage wanted, LanguageNoticeHost host
    )
        : layer_(layer), menu_(menu), wanted_(std::move(wanted)), host_(std::move(host)),
          model_(model()) {
        rebuild();
    }

    /// Returns the screen's name.
    ///
    /// @return language-notice
    [[nodiscard]] std::string_view name() const override { return kScreenName; }

    /// Uses the layer's button sounds.
    ///
    /// @return true
    [[nodiscard]] bool button_sounds() const override { return true; }

    /// Returns the notice centred on the main menu. Empty in a match, over
    /// any other screen, or before it has been laid out.
    ///
    /// @param seen what the screen is placed on
    /// @return its place
    [[nodiscard]] LayerPlacement placement(const LayerView& seen) const override {
        if (seen.match || seen.game_screen != menu_)
            return {};
        int32_t width = 0;
        int32_t height = 0;
        for (const kit::Item& item : list_.items) {
            if (item.role != kit::Role::fill)
                continue;
            width = item.rect.width;
            height = item.rect.height;
            break;
        }
        if (width <= 0 || height <= 0)
            return {};
        return centred_placement(seen, width, height);
    }

    /// Tells that the notice takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that the main menu darkens under the notice.
    ///
    /// @return true
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Lays the notice out at the view's size class.
    ///
    /// @param seen what the screen is placed on
    void lay_out(const LayerView& seen) override {
        if (seen.match || seen.frame.area.width <= 0 || seen.frame.area.height <= 0)
            return;
        if (have_frame_ && seen.frame.area.width == frame_.area.width &&
            seen.frame.area.height == frame_.area.height &&
            seen.frame.size_class == frame_.size_class)
            return;
        frame_ = seen.frame;
        have_frame_ = true;
        rebuild();
    }

    /// Draws the notice.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override { kit::paint(canvas, shown_list()); }

    /// Takes a pointer. A release over an enabled button presses it.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the notice's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return what the notice did
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        kit::PointerOutcome outcome{};
        switch (kind) {
        case ScreenInputKind::pointer_move:
            outcome = kit::pointer_move(interaction_, list_, at);
            break;
        case ScreenInputKind::pointer_down:
            if (button != SDL_BUTTON_LEFT)
                return LayerAnswer::none;
            outcome = finger_reach > 0 ? kit::finger_down(interaction_, list_, at, finger_reach)
                                       : kit::pointer_down(interaction_, list_, at);
            break;
        case ScreenInputKind::pointer_up:
            if (button != SDL_BUTTON_LEFT)
                return LayerAnswer::none;
            outcome = kit::pointer_up(interaction_, list_, at);
            break;
        default:
            return LayerAnswer::none;
        }
        if (outcome.result == kit::PointerResult::activated)
            return activate(outcome.control);
        if (outcome.result == kit::PointerResult::redraw) {
            ++revision_;
            return LayerAnswer::redraw;
        }
        return LayerAnswer::none;
    }

    /// Walks the enabled buttons. The controller can also dismiss for this run.
    ///
    /// @param pressed the key
    /// @param sdl_key the keyboard key, zero for the controller
    /// @return what the notice did
    LayerAnswer key(kit::Key pressed, uint32_t sdl_key) override {
        if (pressed == kit::Key::escape && sdl_key == 0) {
            host_.dismiss();
            return LayerAnswer::close;
        }
        const auto outcome = kit::question_control_key(interaction_, list_, pressed);
        if (outcome.result == kit::KeyResult::redraw) {
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (outcome.result == kit::KeyResult::to_control)
            return activate(outcome.control);
        return LayerAnswer::none;
    }

    /// Takes a turn of the wheel, which the notice swallows.
    ///
    /// @return none
    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::none; }

    /// Returns the display list, with the focus ring on the focused button.
    ///
    /// @return the list
    [[nodiscard]] kit::DisplayList display_list() const override { return shown_list(); }

    /// Returns the pointer and the focus.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override { return interaction_; }

    /// Closes once the language can be shown, and refreshes the size and
    /// the download while it stays.
    ///
    /// @return close when the language can be shown
    LayerAnswer tick() override {
        const uint64_t before = revision_;
        refresh(model());
        const auto* language = languages::find_by_tag(wanted_.tag);
        if (language && languages::playable(*language))
            return LayerAnswer::close;
        return revision_ == before ? LayerAnswer::none : LayerAnswer::redraw;
    }

    /// Returns a number that changes when what the notice draws changes.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// The notice writes nothing as it leaves. Use English wrote already.
    void close(bool /*by_key*/) override {}

    /// Replaces what the notice shows, when it differs.
    ///
    /// @param notice what it shows now
    void refresh(settings::LanguageNotice notice) {
        if (notice == model_)
            return;
        model_ = std::move(notice);
        rebuild();
    }

  private:

    /// Lays the notice out again at the frame it last took.
    void rebuild() {
        kit::Frame frame = frame_;
        if (!have_frame_) {
            frame.size_class = kit::SizeClass::compact;
            frame.area = {0, 0, 640, 480};
        }
        list_ = settings::layout_language_notice(model_, frame, layer_.shared_fonts());
        // Download drops out of the order while the pack is unavailable.
        // Move back to Use English if the download had the ring.
        std::erase_if(list_.tab_order, [&](kit::ControlId id) {
            const auto* button = kit::control_of(list_, id);
            return !button || !button->enabled;
        });
        const auto* marked = kit::control_of(list_, interaction_.focused);
        if (marked && !marked->enabled)
            interaction_.focused = kit::no_control;
        kit::focus_opened(interaction_, list_, true);
        ++revision_;
    }

    /// Returns the list with the focus ring moved onto the focused button.
    ///
    /// @return the list
    [[nodiscard]] kit::DisplayList shown_list() const {
        kit::DisplayList list = list_;
        std::vector<kit::Item> items;
        items.reserve(list.items.size());
        for (kit::Item& item : list.items)
            if (item.role != kit::Role::focus_ring)
                items.push_back(std::move(item));
        list.items = std::move(items);
        kit::mark_states(list, interaction_);
        if (kit::focus_ring_visible(interaction_))
            if (const kit::Control* control = kit::control_of(list, interaction_.focused))
                kit::add_focus_ring(list, control->rect, true);
        return list;
    }

    /// Presses a button. A disabled button does nothing. Use English records
    /// the answer. Download queues the pack.
    ///
    /// @param id the button
    /// @return what the notice did
    LayerAnswer activate(kit::ControlId id) {
        const kit::Control* control = kit::control_of(list_, id);
        if (control == nullptr || !control->enabled)
            return LayerAnswer::none;
        if (control->name == std::string(kScreenName) + ".use-english") {
            use_english();
            return LayerAnswer::close;
        }
        if (control->name == std::string(kScreenName) + ".download") {
            if (!model_.download_enabled)
                return LayerAnswer::none;
            const auto offer =
                host_.offer ? host_.offer() : game_pack(host_.catalogues().get(), wanted_.tag);
            try {
                refused_ = offer.registry.empty() || !host_.download(offer);
            } catch (const std::exception& failure) {
                std::cerr << "open-annihilation: the language download could not start: "
                          << failure.what() << '\n';
                refused_ = true;
            }
            refresh(model());
            return LayerAnswer::redraw;
        }
        return LayerAnswer::none;
    }

    /// Reads what this frame shows, including download progress.
    settings::LanguageNotice model() const {
        const auto& engine = layer_.engine();
        return notice_model(wanted_, host_, *engine.preferences(engine.context), refused_);
    }

    /// Keeps an explicit choice or dismisses just this system language.
    void use_english() {
        const auto& engine = layer_.engine();
        auto& values = *engine.preferences(engine.context);
        try {
            if (wanted_.system_case) {
                auto& stored = values[std::string(settings::key::language_notice_dismissed)];
                stored = settings::language_notice_dismiss_tag(stored, wanted_.tag);
            } else {
                host_.use_english();
                values[std::string(settings::key::language)] = "en";
            }
            engine.write_preferences(engine.context);
        } catch (const std::exception& failure) {
            std::cerr << "open-annihilation: the language notice was not recorded: "
                      << failure.what() << '\n';
        }
    }

    OaLayer& layer_;
    GameScreen menu_{};
    MissingLanguage wanted_;
    LanguageNoticeHost host_;
    bool refused_{};                 ///< The download could not be queued.
    settings::LanguageNotice model_; ///< what the notice shows
    kit::DisplayList list_{};        ///< the question
    kit::Interaction interaction_{}; ///< the pointer and the focus
    kit::Frame frame_{};             ///< the frame it was last laid out on
    bool have_frame_{};              ///< lay_out has seen a frame
    uint64_t revision_{};            ///< changes when the drawing changes
};

} // namespace

std::optional<MissingLanguage> missing_language(
    const oa::platform::preferences::Values& values,
    std::string_view choice,
    const content::Snapshot* catalogues
) {
    const auto raw = preference(values, settings::key::language);
    if (!raw.empty() && !same_tag(raw, languages::system_choice)) {
        const languages::Language* language = languages::find_by_tag(raw);
        if (language != nullptr && language->source == languages::Source::available &&
            languages::meets(language->needs) && !languages::playable(*language))
            return MissingLanguage{std::string(language->tag), false};
        if (!language && catalogues) {
            const auto pack = game_pack(catalogues, raw);
            if (!pack.registry.empty())
                return MissingLanguage{pack.tag, false};
        }
        return std::nullopt;
    }
    if (choice != languages::system_choice)
        return std::nullopt;
    const languages::Language* wanted =
        languages::wanted_language(oa::platform::locale::preferred_locales());
    if (wanted == nullptr || !languages::meets(wanted->needs) ||
        wanted->source != languages::Source::available || languages::playable(*wanted))
        return std::nullopt;
    const auto stored = preference(values, settings::key::language_notice_dismissed);
    if (settings::language_notice_dismissed_has(stored, wanted->tag))
        return std::nullopt;
    return MissingLanguage{std::string(wanted->tag), true};
}

LayerScreen* language_notice_screen(OaLayer* layer) {
    if (!layer)
        return nullptr;
    if (auto* screen = layer->find(kScreenName))
        return screen;
    return layer->waiting(kScreenName);
}

void show_language_notice(
    OaLayer& layer, GameScreen main_menu, MissingLanguage wanted, LanguageNoticeHost host
) {
    layer.show_when_free(
        std::make_unique<LanguageNoticeScreen>(layer, main_menu, std::move(wanted), std::move(host))
    );
}

} // namespace oa::ui::oa_layer
