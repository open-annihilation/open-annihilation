// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/library/library.hpp"

#include <filesystem>
#include <memory>

namespace oa::app {

struct Options;

namespace content {
struct DemoSource;
}

/// Owns the one demo install shared by the Library's two demo rows.
class LibraryDemoDownload {
  public:

    /// Watches the active game's profile without asking a registry until Install.
    /// @param options the launch options, kept alive by the shell
    /// @param local the signed local registry for a test, null for the shipped registry
    explicit LibraryDemoDownload(
        const Options& options, const content::DemoSource* local = nullptr
    );

    /// Stops the current transfer, keeping any complete steps.
    ~LibraryDemoDownload();

    /// Starts the selected demo or cancels the same demo if it is running.
    /// A demo cancelled before its registry answers, as a double click does,
    /// still gets its reason when the registry does not offer it.
    /// @param slot the row the player pressed
    void press(ui::library::GameSlot slot);

    /// Polls any transfer and fills both demo rows, including after a Library refresh.
    /// @param[in,out] games the games visible to the player
    /// @return true when the transfer has changed
    bool update(ui::library::Games& games);

    /// Returns the folder of a demo installed during this visit.
    /// @param slot the selected game
    /// @return the verified folder, empty until installation succeeds
    [[nodiscard]] const std::filesystem::path& installed(ui::library::GameSlot slot) const;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::app
