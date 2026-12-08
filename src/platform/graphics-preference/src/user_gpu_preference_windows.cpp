// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The running executable's graphics card value in the registry, written
// and removed as Windows' own graphics settings do: under
// HKEY_CURRENT_USER, so no administrator is asked, named by the
// executable's full path. Windows before 10 ignores the value, and Windows
// 95, 98 and Me refuse the calls, which leaves the game as it was.
#include "oa/platform/graphics_preference/user_gpu_preference.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstddef>
#include <string_view>
#include <string>
#include <vector>

namespace oa::platform::user_gpu_preference {
namespace {

/// The longest executable path asked for, in UTF-16 units.
constexpr DWORD kLongestPath = 32768;
/// The first unit outside 7-bit ASCII, which the value's fields never hold.
constexpr wchar_t kFirstWide = 0x80;

/// Returns the running executable's full path.
///
/// @return the path; empty where the system does not give it
std::wstring executable_path() {
    std::wstring path(MAX_PATH, L'\0');
    while (path.size() <= kLongestPath) {
        const DWORD length =
            GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0)
            return {};
        if (length < path.size()) {
            path.resize(length);
            return path;
        }
        path.resize(path.size() * 2);
    }
    return {};
}

/// Widens 7-bit ASCII text to UTF-16.
///
/// @param text the text
/// @return the same characters
std::wstring wide_ascii(std::string_view text) {
    std::wstring wide;
    wide.reserve(text.size());
    for (const char character : text)
        wide.push_back(static_cast<wchar_t>(static_cast<unsigned char>(character)));
    return wide;
}

/// Holds an open registry key and closes it when it goes.
class Key {
  public:

    Key() = default;
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;

    /// Closes the key, if one is open.
    ~Key() {
        if (handle_ != nullptr)
            RegCloseKey(handle_);
    }

    /// Returns the key.
    ///
    /// @return the key; null for none
    [[nodiscard]] HKEY get() const noexcept { return handle_; }

    /// Returns where an opening call writes the key.
    ///
    /// @return the handle's address; it holds none yet
    [[nodiscard]] HKEY* out() noexcept { return &handle_; }

  private:

    HKEY handle_{};
};

/// Returns a registry call's error as text.
///
/// @param call the call's name
/// @param status what it returned
/// @return the text
std::string call_error(const char* call, LONG status) {
    return std::string(call) + " returned " + std::to_string(status);
}

/// Reads a text value of a key.
///
/// @param key the key
/// @param name the value's name
/// @param[out] text the value's text, which holds only 7-bit ASCII
/// @param[out] error why it failed
/// @return false where the value cannot be read as such text; true with
///     empty text where there is no value
bool read_value(HKEY key, const std::wstring& name, std::string& text, std::string& error) {
    DWORD type = 0;
    DWORD bytes = 0;
    LONG status = RegQueryValueExW(key, name.c_str(), nullptr, &type, nullptr, &bytes);
    if (status == ERROR_FILE_NOT_FOUND)
        return true;
    if (status != ERROR_SUCCESS) {
        error = call_error("RegQueryValueExW", status);
        return false;
    }
    if (type != REG_SZ) {
        error = "the value is not text";
        return false;
    }
    std::vector<wchar_t> units(bytes / sizeof(wchar_t) + 1, L'\0');
    DWORD size = static_cast<DWORD>(units.size() * sizeof(wchar_t));
    status = RegQueryValueExW(
        key, name.c_str(), nullptr, &type, reinterpret_cast<BYTE*>(units.data()), &size
    );
    if (status != ERROR_SUCCESS) {
        error = call_error("RegQueryValueExW", status);
        return false;
    }
    for (const wchar_t unit : units) {
        if (unit == L'\0')
            break;
        if (unit >= kFirstWide) {
            error = "the value holds text the game does not change";
            return false;
        }
        text.push_back(static_cast<char>(unit));
    }
    return true;
}

} // namespace

Outcome write_choice(Choice choice, std::string& error) {
    const std::wstring name = executable_path();
    if (name.empty()) {
        error = "the executable's path is not known";
        return Outcome::failed;
    }
    const std::wstring path = wide_ascii(key_path);
    Key key;
    // Removing needs no key where there is none; writing makes it.
    const LONG opened =
        choice == Choice::system
            ? RegOpenKeyExW(
                  HKEY_CURRENT_USER, path.c_str(), 0, KEY_QUERY_VALUE | KEY_SET_VALUE, key.out()
              )
            : RegCreateKeyExW(
                  HKEY_CURRENT_USER,
                  path.c_str(),
                  0,
                  nullptr,
                  REG_OPTION_NON_VOLATILE,
                  KEY_QUERY_VALUE | KEY_SET_VALUE,
                  nullptr,
                  key.out(),
                  nullptr
              );
    if (opened == ERROR_FILE_NOT_FOUND && choice == Choice::system)
        return Outcome::unchanged;
    if (opened != ERROR_SUCCESS) {
        error = call_error(choice == Choice::system ? "RegOpenKeyExW" : "RegCreateKeyExW", opened);
        return Outcome::failed;
    }
    std::string existing;
    if (!read_value(key.get(), name, existing, error))
        return Outcome::failed;
    const std::string text = apply_choice(existing, choice);
    if (text == existing)
        return Outcome::unchanged;
    if (text.empty()) {
        const LONG deleted = RegDeleteValueW(key.get(), name.c_str());
        if (deleted != ERROR_SUCCESS && deleted != ERROR_FILE_NOT_FOUND) {
            error = call_error("RegDeleteValueW", deleted);
            return Outcome::failed;
        }
        return Outcome::removed;
    }
    const std::wstring units = wide_ascii(text);
    const LONG status = RegSetValueExW(
        key.get(),
        name.c_str(),
        0,
        REG_SZ,
        reinterpret_cast<const BYTE*>(units.c_str()),
        static_cast<DWORD>((units.size() + 1) * sizeof(wchar_t))
    );
    if (status != ERROR_SUCCESS) {
        error = call_error("RegSetValueExW", status);
        return Outcome::failed;
    }
    return Outcome::written;
}

} // namespace oa::platform::user_gpu_preference
