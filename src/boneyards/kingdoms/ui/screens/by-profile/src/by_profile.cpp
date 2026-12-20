// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the three profile dialogues show, what their buttons send and what the
// player is told. Each waits for the player's profile: an edit that has not
// been filled yet, or that changes nothing, closes without sending.

#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"

#include "oa/base/text.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "profile_page.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_profile {
namespace {

using oa::formats::gui::Widget;
namespace shown = oa::kingdoms::ui::screens_multiplayer;

constexpr std::string_view kViewScreen = "byviewprofiledialogue";
constexpr std::string_view kEditScreen = "byprofileeditdialogue";
constexpr std::string_view kRegistrationScreen = "byeditregistrationdialogue";
constexpr std::string_view kPasswordEntry = "ChangePassword";
constexpr std::string_view kAffiliation = "EditAffiliation";
constexpr std::string_view kSlider = "HTMLSlider";
/// The contact line and the biography hold this many characters.
constexpr std::size_t kProfileCharacters = 255;
constexpr std::size_t kFieldCapacity = 0x400;
constexpr int32_t kChecked = 4;
constexpr int32_t kUnchecked = 3;
/// A button's faces: greyed and refusing a press, and ready for one.
constexpr int32_t kDisabled = 0;
constexpr int32_t kReady = 2;

/// What a member of a house who wants another affiliation reads, one after
/// the other. The last is all the game does about leaving a house.
constexpr const char* kHouseMember =
    "You are currently a member of a house. You may not change your affiliation while you are a "
    "house member. To resign from your house press ok.";
constexpr const char* kLeaveHouse = "You are about to leave your House. Press Ok to confirm.";
constexpr const char* kLeaveUnfinished =
    "Congrats, you got this far. But, sorry this part isn't done yet. Don't feel bad, go talk to "
    "Jeff - He'll buy you some coffee";

/// The fields the profile page names; a ladder standing's are added to them.
constexpr const char* kPageFields[] = {
    "LOGINNAME",
    "VISITCOUNT",
    "BONETIME",
    "PAGEIGNORE",
    "DISCONNECTS",
    "CONTACTINFO",
    "BIOBOX",
    "CRUSADES_JOINDATE",
    "CRUSADES_ALLEGIANCE",
    "CRUSADES_RANK",
    "CRUSADES_RANK_TITLE",
};

/// Reads a field as the page prints it: a text as it is and a number in decimal.
bool read_field(void* context, const char* key, std::string& text) {
    const auto& fields = *static_cast<const screens::ProfileFields*>(context);
    char value[kFieldCapacity] = {};
    if (fields.get_string(fields.user, key, value, sizeof value)) {
        text = value;
        return true;
    }
    int32_t number{};
    uint32_t count{};
    if (!fields.get_int(fields.user, key, &number)) {
        if (!fields.get_uint(fields.user, key, &count))
            return false;
        // The page prints an unsigned number as a signed one too.
        number = static_cast<int32_t>(count);
    }
    text = std::to_string(number);
    return true;
}

Widget* find(Widget& panel, std::string_view name) {
    for (Widget& control : panel.children)
        if (control.name.text == name)
            return &control;
    return nullptr;
}

/// Returns an entry's text; empty when the panel has no such entry.
std::string entry(Widget& panel, std::string_view name) {
    const Widget* control = find(panel, name);
    return control != nullptr ? control->edit_text.text : std::string{};
}

void fill_entry(Widget& panel, std::string_view name, const std::string& text) {
    if (Widget* control = find(panel, name))
        control->edit_text = {static_cast<int32_t>(text.size()), text};
}

void set_face(Widget& panel, std::string_view name, int32_t face) {
    if (Widget* control = find(panel, name))
        control->state = face;
}

/// Takes a control out of sight.
void hide(Widget& panel, std::string_view name) {
    if (Widget* control = find(panel, name)) {
        control->frames.clear();
        control->texts.clear();
        control->width = 0;
        control->state = 0;
    }
}

/// An edit dialogue's fields as the server last gave them.
struct Loaded {
    std::string contact{};
    std::string biography{};
    std::string email{};
    bool ignores_pages{};
    uint32_t house{}; ///< the player's house; 0 outside one
};

} // namespace

struct ProfileDialogues::State {
    std::optional<BoneyardsService> service{};
    std::optional<uint32_t> player{};
    std::vector<std::string_view> open{};
    std::vector<shown::DialogueNotice> notices{};
    /// The question about the player's house that was asked last.
    const char* house_question{};

    PageFields fields{};
    /// The viewed profile's answer has come and is not shown yet.
    bool view_arrived{};
    ProfilePage page{};

    /// The answers the edit dialogues wait for. An empty one has not come.
    std::optional<Loaded> edit{}, registration{};
    bool edit_arrived{}, registration_arrived{};

    static State& self(void* context) { return *static_cast<State*>(context); }

    [[nodiscard]] bool is_open(std::string_view screen) const {
        return std::ranges::find(open, screen) != open.end();
    }

    void close(std::string_view screen) { std::erase(open, screen); }

    /// Puts a dialogue over the others, or starts it again.
    void show(std::string_view screen) {
        close(screen);
        open.push_back(screen);
    }

    void tell(const char* text) { notices.push_back({text, false}); }

    void ask_about_house(const char* text) {
        house_question = text;
        notices.push_back({text, true});
    }

    /// Opens the registration over the profile it was chosen from.
    void open_registration() {
        registration.reset();
        registration_arrived = false;
        show(kRegistrationScreen);
        service->request_profile(
            service->user,
            *player,
            [](void* context, bool, const screens::ProfileFields* reply) {
                State& s = self(context);
                if (!s.is_open(kRegistrationScreen))
                    return;
                Loaded loaded;
                read_field(const_cast<screens::ProfileFields*>(reply), "EMAIL", loaded.email);
                s.registration = std::move(loaded);
                s.registration_arrived = true;
            },
            nullptr,
            this
        );
    }

    /// Sends a change; the answer closes its dialogue and tells the player.
    void submit(const ProfileEdits& edits, ProfileUpdatedCallback updated) {
        const ServiceResult sent =
            service->submit_profile(service->user, *player, &edits, updated, this);
        // A change that could not be sent is refused as the server would.
        if (sent != ServiceResult::pending && sent != ServiceResult::ok)
            updated(this, false);
    }

    void save_profile(Widget& panel) {
        if (!edit) {
            close(kEditScreen);
            return;
        }
        const std::string contact = entry(panel, "EMail");
        const std::string biography = entry(panel, "Biography");
        const Widget* pages = find(panel, "PagesOkay");
        const bool ignores_pages = pages != nullptr && pages->state == kChecked;
        if (contact == edit->contact && biography == edit->biography &&
            ignores_pages == edit->ignores_pages) {
            close(kEditScreen);
            return;
        }
        set_face(panel, "Okay", kDisabled);
        ProfileEdits edits{};
        if (!biography.empty())
            screens::add_profile_edit(&edits, "BIOBOX", biography.c_str());
        if (!contact.empty())
            screens::add_profile_edit(&edits, "CONTACTINFO", contact.c_str());
        screens::add_profile_edit(&edits, "PAGEIGNORE", ignores_pages ? "Yes" : "No");
        submit(edits, [](void* context, bool ok) {
            State& s = self(context);
            s.tell(
                ok ? "Profile updated successfully."
                   : "Profile could not be updated.\nTry again later."
            );
            s.close(kEditScreen);
        });
    }

    void save_registration(Widget& panel) {
        const std::string password = entry(panel, kPasswordEntry);
        const std::string email = entry(panel, "ChangeEmail");
        if (!registration || (email == registration->email && password.empty())) {
            close(kRegistrationScreen);
            return;
        }
        set_face(panel, "Okay", kDisabled);
        ProfileEdits edits{};
        if (!password.empty())
            screens::add_profile_edit(&edits, "PASSWORD", password.c_str());
        if (!email.empty())
            screens::add_profile_edit(&edits, "EMAIL", email.c_str());
        submit(edits, [](void* context, bool ok) {
            State& s = self(context);
            s.tell(
                ok ? "Registration updated successfully."
                   : "Registration could not be updated.\nTry again later."
            );
            s.close(kRegistrationScreen);
        });
    }
};

ProfileDialogues::ProfileDialogues() : state_(std::make_unique<State>()) {
}

ProfileDialogues::~ProfileDialogues() = default;

void ProfileDialogues::set_font_folder(std::string folder) {
    state_->page.set_font_folder(std::move(folder));
}

void ProfileDialogues::bind(const BoneyardsService* service) {
    State& s = *state_;
    s.open.clear();
    s.notices.clear();
    s.player.reset();
    s.service.reset();
    if (service != nullptr)
        s.service = *service;
}

void ProfileDialogues::set_player(uint32_t user_id) {
    state_->player = user_id;
}

bool ProfileDialogues::view(uint32_t user_id) {
    State& s = *state_;
    if (!s.service || !s.player)
        return false;
    s.fields.clear();
    s.view_arrived = false;
    s.show(kViewScreen);
    s.service->request_profile(
        s.service->user,
        user_id,
        [](void* context, bool, const screens::ProfileFields* reply) {
            State& owner = State::self(context);
            if (!owner.is_open(kViewScreen))
                return;
            for (const char* key : kPageFields)
                if (std::string text;
                    read_field(const_cast<screens::ProfileFields*>(reply), key, text))
                    owner.fields[key] = text;
            owner.view_arrived = true;
        },
        [](void* context,
           int32_t ladder_id,
           int32_t ladder_subid,
           const screens::ProfileFields* reply) {
            State& owner = State::self(context);
            if (owner.is_open(kViewScreen))
                add_ladder_fields(
                    ladder_id,
                    ladder_subid,
                    read_field,
                    const_cast<screens::ProfileFields*>(reply),
                    owner.fields
                );
        },
        &s
    );
    return true;
}

bool ProfileDialogues::edit() {
    State& s = *state_;
    if (!s.service || !s.player)
        return false;
    s.edit.reset();
    s.edit_arrived = false;
    s.show(kEditScreen);
    s.service->request_profile(
        s.service->user,
        *s.player,
        [](void* context, bool, const screens::ProfileFields* reply) {
            State& owner = State::self(context);
            if (!owner.is_open(kEditScreen))
                return;
            auto* fields = const_cast<screens::ProfileFields*>(reply);
            Loaded loaded;
            read_field(fields, "CONTACTINFO", loaded.contact);
            read_field(fields, "BIOBOX", loaded.biography);
            std::string ignores;
            read_field(fields, "PAGEIGNORE", ignores);
            loaded.ignores_pages = oa::base::text::iequals(ignores, "yes");
            fields->get_uint(fields->user, "TEAM_ID", &loaded.house);
            owner.edit = std::move(loaded);
            owner.edit_arrived = true;
        },
        nullptr,
        &s
    );
    return true;
}

std::string_view ProfileDialogues::screen() const {
    return state_->open.empty() ? std::string_view{} : state_->open.back();
}

void ProfileDialogues::opened(Widget& panel, const oa::AssetStore& files) {
    if (screen() == kViewScreen) {
        state_->page.load(files, {});
        return;
    }
    if (screen() != kEditScreen)
        return;
    // The filter is not offered: its box is hidden and its choice is not sent.
    hide(panel, "ObscenityFilter");
    hide(panel, "StaticObsFilter");
    set_face(panel, kAffiliation, kDisabled);
}

bool ProfileDialogues::refresh(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    if (screen() == kViewScreen) {
        if (!std::exchange(s.view_arrived, false))
            return false;
        Widget* name = find(panel, "PlayerName");
        if (name != nullptr && name->state >= 0) {
            const auto face = static_cast<std::size_t>(name->state);
            if (name->texts.size() <= face)
                name->texts.resize(face + 1);
            const auto login = s.fields.find("LOGINNAME");
            const std::string title =
                (login != s.fields.end() ? login->second : std::string{}) + "'s Profile";
            name->texts[face].text = {static_cast<int32_t>(title.size()), title};
        }
        s.page.load(files, s.fields);
        return true;
    }
    if (screen() == kEditScreen && std::exchange(s.edit_arrived, false)) {
        fill_entry(panel, "EMail", s.edit->contact);
        fill_entry(panel, "Biography", s.edit->biography);
        if (Widget* pages = find(panel, "PagesOkay"))
            pages->state = s.edit->ignores_pages ? kChecked : kUnchecked;
        set_face(panel, kAffiliation, kReady);
        return true;
    }
    if (screen() == kRegistrationScreen && std::exchange(s.registration_arrived, false)) {
        fill_entry(panel, "ChangeEmail", s.registration->email);
        return true;
    }
    return false;
}

void ProfileDialogues::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (const Widget* pressed = find(panel, control);
        pressed != nullptr && pressed->kind == oa::formats::gui::Kind::button &&
        pressed->state == kDisabled)
        return;
    if (control == "Cancel")
        dismiss();
    else if (control == "EditReg" && screen() == kEditScreen)
        s.open_registration();
    else if (control == kAffiliation && s.edit && s.edit->house != 0)
        s.ask_about_house(kHouseMember);
    else if (control != "Okay")
        return;
    else if (screen() == kViewScreen)
        dismiss();
    else if (screen() == kEditScreen)
        s.save_profile(panel);
    else if (screen() == kRegistrationScreen)
        s.save_registration(panel);
}

void ProfileDialogues::dismiss() {
    if (!state_->open.empty())
        state_->open.pop_back();
}

shown::DialogueNotice ProfileDialogues::take_notice() {
    auto& notices = state_->notices;
    if (notices.empty())
        return {};
    shown::DialogueNotice notice = std::move(notices.front());
    notices.erase(notices.begin());
    return notice;
}

void ProfileDialogues::agree() {
    State& s = *state_;
    if (s.house_question == kHouseMember)
        s.ask_about_house(kLeaveHouse);
    else if (s.house_question == kLeaveHouse)
        s.tell(kLeaveUnfinished);
}

std::size_t ProfileDialogues::text_limit(std::string_view control) const {
    // The registration's entries hold whatever one change can carry.
    return control == "EMail" || control == "Biography" ? kProfileCharacters
                                                        : kProfileEditValueCapacity - 1;
}

bool ProfileDialogues::masked(std::string_view control) const {
    return control == kPasswordEntry;
}

std::span<const shown::DialoguePicture> ProfileDialogues::pictures() const {
    if (screen() != kViewScreen)
        return {};
    return state_->page.pictures();
}

shown::DialogueScroll ProfileDialogues::scroll() const {
    if (screen() != kViewScreen)
        return {};
    return {kSlider, state_->page.last(), state_->page.position()};
}

void ProfileDialogues::scroll_to(int32_t position) {
    state_->page.scroll_to(position);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_profile
