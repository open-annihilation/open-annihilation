// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The registration form as both games fill it in: Total Annihilation's asks
// for the password twice and for the Rules of Conduct, and a form with one
// password entry asks for neither and has its own limit for the name.
#include "oa/boneyards/screens/registration.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace screens = oa::boneyards::screens;
namespace check = oa::boneyards::screens::registration_check;

namespace {

/// Opens a form and types into it, the password once.
screens::RegistrationForm typed(const char* name, int32_t single_entry) {
    screens::RegistrationForm form{};
    screens::registration_form_init(&form);
    form.single_entry = single_entry;
    std::snprintf(form.name, sizeof form.name, "%s", name);
    std::snprintf(form.password, sizeof form.password, "secret");
    std::snprintf(form.email, sizeof form.email, "check@example.org");
    return form;
}

/// The password a second time and the rules are asked for, unless the form has
/// one entry.
void check_password_entries() {
    auto twice = typed("oa_check", 0);
    OA_CHECK(screens::registration_form_submit(&twice) == check::password_mismatch);
    OA_CHECK(std::string_view(twice.status[2]) == "The passwords do not match.");
    std::snprintf(twice.confirm, sizeof twice.confirm, "secret");
    OA_CHECK(screens::registration_form_submit(&twice) == check::rules);
    twice.rules = 1;
    OA_CHECK(screens::registration_form_submit(&twice) == check::ok && twice.sending == 1);

    auto once = typed("oa_check", 1);
    OA_CHECK(screens::registration_form_submit(&once) == check::ok && once.sending == 1);
    // An answered form that is given up can be sent again.
    screens::registration_form_receive(&once);
    screens::registration_form_abandon(&once);
    OA_CHECK(once.sending == 0 && screens::registration_form_submit(&once) == check::ok);
}

/// A form says how long a name is, and holds it to that.
void check_name_limit() {
    for (const char* name : {"abcdefghijklmno", "abcdefghijklmnop"}) {
        auto fits = typed(name, 1);
        OA_CHECK(screens::registration_form_submit(&fits) == check::ok);
    }
    auto over = typed("abcdefghijklmnopq", 1);
    OA_CHECK(screens::registration_form_submit(&over) == check::name_too_long);
    OA_CHECK(std::string_view(over.status[2]) == "Choose a name of 3 to 16 characters.");
}

} // namespace

int main() {
    check_password_entries();
    check_name_limit();
    return oa::test::check_exit_status();
}
