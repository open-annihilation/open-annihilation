// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opening a web address: only an http or https address that names its host
// plainly is handed to an opener. An extension's goes to the opener the
// running game installed, and a Steam Deck in Game Mode has no browser to
// hand one to.
#include "oa/app/shell/web_address.hpp"

#include "oa/app/shell/web_address_opener.hpp"
#include "oa/platform/machine.hpp"

#include <string_view>

namespace oa::app {
namespace {

/// The https scheme and its separator, in lower case.
constexpr std::string_view https_scheme = "https://";
/// The http scheme and its separator, in lower case.
constexpr std::string_view http_scheme = "http://";
/// The first byte that is not an ASCII control.
constexpr unsigned char first_printable = 0x20;
/// The ASCII delete control.
constexpr unsigned char delete_control = 0x7f;

/// Tells whether `text` begins with `scheme`, ignoring the case of letters.
///
/// @param text the address
/// @param scheme the scheme and its separator, in lower case
/// @return true when `text` begins with `scheme`
bool starts_with_scheme(std::string_view text, std::string_view scheme) noexcept {
    if (text.size() < scheme.size())
        return false;
    for (std::size_t index = 0; index < scheme.size(); ++index) {
        unsigned char byte = static_cast<unsigned char>(text[index]);
        if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<unsigned char>(byte - 'A' + 'a');
        if (byte != static_cast<unsigned char>(scheme[index]))
            return false;
    }
    return true;
}

/// The opener open_web_address(const char*) uses: the runtime's web link
/// hooks while a game runs, else empty.
WebAddressOpener installed_opener{};

} // namespace

bool acceptable_web_address(const char* address) noexcept {
    if (address == nullptr)
        return false;
    const std::string_view text(address);
    std::string_view body;
    if (starts_with_scheme(text, https_scheme))
        body = text.substr(https_scheme.size());
    else if (starts_with_scheme(text, http_scheme))
        body = text.substr(http_scheme.size());
    else
        return false;
    // The host and port end at the path, the query or the fragment.
    const std::string_view authority = body.substr(0, body.find_first_of("/?#"));
    if (authority.empty() || authority.front() == ':')
        return false;
    // What precedes an '@' here is a user name, however much it looks like a
    // host. In a path or a query an '@' is an ordinary character.
    if (authority.find('@') != std::string_view::npos)
        return false;
    for (const char byte : body) {
        const auto value = static_cast<unsigned char>(byte);
        if (value < first_printable || value == delete_control || value == ' ')
            return false;
        // Browsers read a backslash as a slash, so it can end the host early.
        if (value == '\\')
            return false;
    }
    return true;
}

bool web_address_available() noexcept {
    return oa::platform::web_address_available();
}

bool open_web_address_with(const char* address, const WebAddressOpener& opener) {
    if (!acceptable_web_address(address) || opener.open == nullptr)
        return false;
    return opener.open(opener.context, address);
}

void install_web_address_opener(const WebAddressOpener& opener) noexcept {
    installed_opener = opener;
}

WebAddressOpener installed_web_address_opener() noexcept {
    return installed_opener;
}

void uninstall_web_address_opener(const WebAddressOpener& mine) noexcept {
    if (installed_opener.open == mine.open && installed_opener.context == mine.context)
        installed_opener = {};
}

bool open_web_address(const char* address) {
    if (!web_address_available())
        return false;
    return open_web_address_with(address, installed_opener);
}

} // namespace oa::app
