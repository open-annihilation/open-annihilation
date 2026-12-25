// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// open_web_address through a stub opener: an http or https address reaches
// the opener unchanged, and every other scheme, and an address that can lead
// to another host than it seems to name, is refused without a call.
// web_address_available follows the machine: no on a Steam Deck in Game Mode.
// An extension's address goes to the opener the runtime installed, nowhere
// without one, and the recorded web links keep it and write it to standard
// error instead of opening a browser.
#include "web_address.hpp"

#include "oa/app/extension.hpp"
#include "oa/app/web_link.hpp"
#include "oa/platform/machine.hpp"
#include "oa/test/check.hpp"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

/// What the stub opener was asked to open.
struct Opened {
    int calls{};
    const void* context_seen{};
    std::string address{};
    bool accept{true};
};

/// Records the address and returns the record's accept flag.
///
/// @param context the Opened record
/// @param address the address the entry handed over
/// @return Opened::accept
bool record_open(void* context, const char* address) {
    auto& opened = *static_cast<Opened*>(context);
    ++opened.calls;
    opened.context_seen = context;
    opened.address = address == nullptr ? std::string{} : address;
    return opened.accept;
}

/// Returns a stub opener that records into `opened`.
///
/// @param opened the record
/// @return the opener
oa::app::WebAddressOpener stub_opener(Opened& opened) {
    oa::app::WebAddressOpener opener{};
    opener.context = &opened;
    opener.open = record_open;
    return opener;
}

/// An http or https address reaches the stub, in the spelling it was given.
void http_and_https_reach_the_opener() {
    const char* addresses[] = {
        "https://example.com/path?q=1#top",
        "http://example.com",
        "HTTPS://Example.COM/Register",
        "hTTp://127.0.0.1:80/",
        "https://example.com/@author/page?mail=a@b.example#@top",
        "https://example.com?to=a@b.example",
        "https://example.com/a%20b%5Cc%40d",
        "https://example.com/\xe5\x9c\xb0\xe5\x9b\xbe",
    };
    for (const char* address : addresses) {
        Opened opened{};
        OA_CHECK(oa::app::open_web_address_with(address, stub_opener(opened)));
        OA_CHECK(opened.calls == 1);
        OA_CHECK(opened.context_seen == &opened);
        OA_CHECK(opened.address == address);
    }
}

/// A scheme other than http or https, and a malformed address, is refused.
void other_schemes_are_refused() {
    const char* refused[] = {
        nullptr,
        "",
        "example.com",
        "http://",
        "https://",
        "HTTP://",
        "http:/example.com",
        "http:example.com",
        "https:example.com",
        "file:///tmp/page",
        "ftp://example.com",
        "javascript:alert(1)",
        "data:text/plain,hello",
        "steam://open",
        "about:blank",
        " http://example.com",
        "https://example.com/a b",
        "https://example.com/\nfile://elsewhere",
        "http://example.com\t",
        "https://example.com/\x7f",
    };
    for (const char* address : refused) {
        Opened opened{};
        OA_CHECK(!oa::app::open_web_address_with(address, stub_opener(opened)));
        OA_CHECK(opened.calls == 0);
        OA_CHECK(opened.address.empty());
    }
}

/// An address that can lead to another host than it seems to name, or names none, is refused.
void misleading_addresses_are_refused() {
    const char* refused[] = {
        "https://trusted.example@evil.example/",
        "https://user:pass@example.com/a",
        "https://@example.com",
        "https://evil.example\\@trusted.example/",
        "https://example.com/a\\b",
        "https://example.com/?q=a\\b",
        "https:///example.com",
        "https://?q=1",
        "https://#top",
        "https://:443/",
    };
    for (const char* address : refused) {
        Opened opened{};
        OA_CHECK(!oa::app::acceptable_web_address(address));
        OA_CHECK(!oa::app::open_web_address_with(address, stub_opener(opened)));
        OA_CHECK(opened.calls == 0);
    }
}

/// An opener that cannot open the address is told, and the entry says so.
void an_opener_that_cannot_open_is_still_told() {
    Opened opened{};
    opened.accept = false;
    const char* address = "https://example.com";
    OA_CHECK(!oa::app::open_web_address_with(address, stub_opener(opened)));
    OA_CHECK(opened.calls == 1);
    OA_CHECK(opened.address == address);
}

/// A null open function refuses a good address and is not called.
void a_null_opener_opens_nothing() {
    oa::app::WebAddressOpener opener{};
    OA_CHECK(!oa::app::open_web_address_with("https://example.com", opener));
}

/// The extension's availability entry is the machine's own answer.
void availability_follows_the_machine() {
    const bool steam_deck =
        oa::platform::running_steam_deck_model() != oa::platform::SteamDeckModel::none;
    const bool game_mode = oa::platform::running_in_steam_game_mode();
    OA_CHECK(
        oa::app::web_address_available() ==
        oa::platform::web_address_available(steam_deck, game_mode)
    );
}

/// Without an installed opener, an extension's address opens nothing.
void nothing_opens_without_an_installed_opener() {
    oa::app::install_web_address_opener(oa::app::WebAddressOpener{});
    OA_CHECK(oa::app::installed_web_address_opener().open == nullptr);
    OA_CHECK(!oa::app::open_web_address("https://example.com"));
}

/// An extension's address reaches the installed opener, by the same scheme rules.
void the_installed_opener_takes_extension_addresses() {
    Opened opened{};
    oa::app::install_web_address_opener(stub_opener(opened));
    OA_CHECK(oa::app::installed_web_address_opener().context == &opened);
    // A Steam Deck in Game Mode hands no address on.
    const bool available = oa::app::web_address_available();
    OA_CHECK(oa::app::open_web_address("https://example.com/register") == available);
    OA_CHECK(opened.calls == (available ? 1 : 0));
    if (available)
        OA_CHECK(opened.address == "https://example.com/register");
    OA_CHECK(!oa::app::open_web_address("file:///tmp/page"));
    OA_CHECK(opened.calls == (available ? 1 : 0));
    oa::app::install_web_address_opener(oa::app::WebAddressOpener{});
}

/// The recorded web links keep an extension's address and write it on standard error.
void recorded_links_keep_and_tell_the_address() {
    if (!oa::app::web_address_available())
        return;
    std::vector<std::string> requests;
    const oa::app::WebLinkHooks hooks = oa::app::recorded_web_links(requests);
    oa::app::WebAddressOpener opener{};
    opener.context = hooks.context;
    opener.open = hooks.open;
    oa::app::install_web_address_opener(opener);
    std::ostringstream told;
    std::streambuf* const before = std::cerr.rdbuf(told.rdbuf());
    const bool opened = oa::app::open_web_address("https://example.test/register");
    const bool refused = !oa::app::open_web_address("steam://open");
    std::cerr.rdbuf(before);
    oa::app::install_web_address_opener(oa::app::WebAddressOpener{});
    OA_CHECK(opened);
    OA_CHECK(refused);
    OA_CHECK(requests.size() == 1 && requests[0] == "https://example.test/register");
    OA_CHECK(
        told.str() ==
        std::string(oa::app::recorded_web_link_line) + "https://example.test/register\n"
    );
    OA_CHECK(told.str() == "open-annihilation: link: would open https://example.test/register\n");
}

} // namespace

int main() {
    http_and_https_reach_the_opener();
    other_schemes_are_refused();
    misleading_addresses_are_refused();
    an_opener_that_cannot_open_is_still_told();
    a_null_opener_opens_nothing();
    availability_follows_the_machine();
    nothing_opens_without_an_installed_opener();
    the_installed_opener_takes_extension_addresses();
    recorded_links_keep_and_tell_the_address();
    return oa::test::check_exit_status();
}
