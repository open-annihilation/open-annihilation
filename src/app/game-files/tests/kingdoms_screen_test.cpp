// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Game files with a desktop search, a device picker, and the real copy worker.
#include "oa/app/game_files/kingdoms_screen.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <fstream>

namespace {
using namespace oa::app;
using namespace oa::app::game_files;
namespace view = oa::ui::game_files;
using view::Command;
using view::Step;
using view::Problem;

std::vector<LocatedInstall> found;

std::vector<LocatedInstall> search() {
    return found;
}

struct Device {
    uint64_t free = 100;
    std::vector<std::string> released;

    GameFilesHooks hooks() {
        GameFilesHooks result;
        result.context = this;
        result.free_space = [](void* self, const char*, uint64_t* amount) {
            *amount = static_cast<Device*>(self)->free;
            return true;
        };
        result.release_source = [](void* self, const char* path) {
            static_cast<Device*>(self)->released.emplace_back(path);
        };
        result.show_picker = [](void*, PickKind, PickerDone, void*) {};
        return result;
    }
};

void archive(const fs::path& file) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary).write("HAPI\0\0\2\0", 8);
}

void desktop(const fs::path& root, const fs::path& source) {
    view::Model model;
    LocatedInstall selected;
    KingdomsScreen other(model, nullptr, root, {});
    OA_CHECK(!other.open(search));
    OA_CHECK(!other.system_picker());
    model.step = Step::copying;
    OA_CHECK(!other.busy());
    model.step = Step::first_run;
    model.sheet = view::Sheet::stop;
    KingdomsScreen chooser(model, &selected, root, {});
    found = {{root / "missing", "totala", "Steam"}, {source, "kingdoms", "GOG"}};
    OA_CHECK(chooser.open(search));
    OA_CHECK(model.sheet == view::Sheet::none);
    OA_CHECK(chooser.system_picker());
    OA_CHECK(model.files.offers_other_game && model.offers_pick_folder && model.choosing_install);
    OA_CHECK(model.free_known && model.free_bytes > 0);
    OA_CHECK(model.step == Step::nested_offer && !model.found_install);
    OA_CHECK(model.nested.size() == 2);
    if (model.nested.size() == 2) {
        OA_CHECK(
            model.nested[0] ==
            "Total Annihilation · Steam · Incomplete · " + path_to_utf8(root / "missing")
        );
        OA_CHECK(model.nested[1] == "TA: Kingdoms · GOG · Playable · " + path_to_utf8(source));
    }
    OA_CHECK(chooser.handle({Command::use_nested, 1}).command == Command::play);
    OA_CHECK(selected.folder == source && selected.game_id == "kingdoms");
    OA_CHECK(chooser.handle({Command::back}).command == Command::none);
    OA_CHECK(!model.choosing_install && model.nested.empty() && model.step == Step::first_run);
    found.erase(found.begin());
    OA_CHECK(chooser.open(search));
    OA_CHECK(model.found_install);
    OA_CHECK(chooser.picked(FolderPick::cancelled, {}, {}).command == Command::none);
    OA_CHECK(model.step == Step::nested_offer);
    OA_CHECK(chooser.picked(FolderPick::unavailable, {}, "denied").command == Command::none);
    OA_CHECK(
        model.step == Step::problem && model.problem == Problem::picker_failed &&
        model.detail == "denied"
    );
    OA_CHECK(chooser.handle({Command::retry}).command == Command::pick_game_folder);
    OA_CHECK(chooser.handle({Command::back}).command == Command::none);
    OA_CHECK(!model.found_install);
    OA_CHECK(chooser.handle({Command::choose_totala}).command == Command::play);
    OA_CHECK(selected.game_id == "totala" && selected.folder.empty());
    found.clear();
    OA_CHECK(chooser.open(search));
    OA_CHECK(model.step == Step::first_run);
    OA_CHECK(chooser.picked(FolderPick::chosen, root, {}).command == Command::none);
    OA_CHECK(model.step == Step::problem && model.problem == Problem::cannot_play);
}

/// Closes the screen with one cancelled check and one still awaiting publication.
void close_during_check(const fs::path& root) {
    Device device;
    view::Model model;
    model.offers_copy_yourself = true;
    LocatedInstall selected;
    const auto first = root / "unfinished.dmg";
    const auto second = root / "another.dmg";
    {
        KingdomsScreen screen(model, &selected, root / "closing-check", device.hooks());
        OA_CHECK(screen.open(search));
        OA_CHECK(screen.picked(FolderPick::chosen, first, {}).command == Command::none);
        OA_CHECK(screen.handle({Command::back}).command == Command::none);
        OA_CHECK(model.step == Step::first_run && !screen.busy());
        OA_CHECK(screen.picked(FolderPick::chosen, second, {}).command == Command::none);
        OA_CHECK(model.step == Step::looking && screen.busy());
    }
    OA_CHECK(device.released.size() == 2);
    OA_CHECK(std::ranges::count(device.released, path_to_utf8(first)) == 1);
    OA_CHECK(std::ranges::count(device.released, path_to_utf8(second)) == 1);
    OA_CHECK(selected.folder.empty() && model.step == Step::looking);
}

void complete(KingdomsScreen& screen, view::Model& model, uint64_t bytes) {
    OA_CHECK(screen.handle({Command::start_copy}).command == Command::none);
    OA_CHECK(screen.busy() && model.step == Step::copying && model.progress.total_bytes == bytes);
    OA_CHECK(screen.handle({Command::back}).command == Command::none);
    OA_CHECK(screen.busy());
    for (int attempt = 0; attempt < 5000 && !screen.poll(); ++attempt)
        oa::base::threads::sleep_ms(1);
    OA_CHECK(!screen.busy() && !screen.poll() && screen.held() == 0);
}

void device_copy(const fs::path& root, const fs::path& source) {
    Device device;
    view::Model model;
    model.offers_copy_yourself = true;
    // Closing the screen before Copy gives the source back to the picker.
    {
        LocatedInstall unused;
        KingdomsScreen dismissed(model, &unused, root / "unused", device.hooks());
        OA_CHECK(dismissed.open(search));
        OA_CHECK(dismissed.picked(FolderPick::chosen, source, {}).command == Command::none);
    }
    OA_CHECK(device.released == std::vector<std::string>{path_to_utf8(source)});
    device.released.clear();
    model = {};
    model.offers_copy_yourself = true;
    const auto dest = root / "new" / "Kingdoms";
    LocatedInstall selected;
    KingdomsScreen screen(model, &selected, dest, device.hooks());
    OA_CHECK(screen.open(search));
    OA_CHECK(!screen.system_picker() && !screen.busy() && !screen.poll() && screen.held() == 0);
    OA_CHECK(model.free_bytes == 100 && model.free_known);
    OA_CHECK(screen.handle({Command::check_copied}).command == Command::none);
    OA_CHECK(model.step == Step::problem && model.problem == Problem::cannot_play);
    OA_CHECK(screen.picked(FolderPick::chosen, source, {}).command == Command::none);
    OA_CHECK(screen.held() == 1 && device.released.empty());
    OA_CHECK(model.location == "source" && model.source_checked);
    OA_CHECK(model.step == Step::ready_to_copy && model.parts.size() == 7);
    if (model.parts.size() != 7)
        return;
    const auto& base = model.parts[0];
    OA_CHECK(base.kind == view::PartKind::kingdoms_base && base.files == "data.hpi");
    OA_CHECK(base.bytes == 8 && base.count == 1 && !base.has_switch && base.on);
    const auto& iron = model.parts[1];
    OA_CHECK(iron.mark == view::Mark::found && iron.has_switch && iron.on && iron.bytes == 16);
    OA_CHECK(
        model.parts[2].mark == view::Mark::missing && !model.parts[2].has_switch &&
        !model.parts[2].on
    );
    OA_CHECK(model.parts[3].has_switch && model.parts[3].on && model.parts[3].bytes == 8);
    OA_CHECK(model.copy_bytes == 32 && model.need_bytes == 32 && !model.space_short);
    model.parts[3].on = false;
    device.free = 23;
    OA_CHECK(screen.handle({Command::redraw}).command == Command::redraw);
    OA_CHECK(model.copy_bytes == 24 && model.need_bytes == 24 && model.space_short);
    OA_CHECK(screen.handle({Command::start_copy}).command == Command::none);
    OA_CHECK(model.step == Step::problem && model.problem == Problem::short_space);
    device.free = 24;
    OA_CHECK(screen.handle({Command::recheck_space}).command == Command::none);
    OA_CHECK(model.step == Step::ready_to_copy && !model.space_short && model.free_bytes == 24);
    model.scroll_points = 5;
    complete(screen, model, 24);
    OA_CHECK(model.step == Step::ready_to_play && model.uses_bytes == 24 && !model.scroll_points);
    OA_CHECK(model.ready_summary == "Total Annihilation: Kingdoms with Iron Plague.");
    OA_CHECK(selected.folder == dest && selected.game_id == "kingdoms");
    OA_CHECK(device.released == std::vector<std::string>{path_to_utf8(source)});
    OA_CHECK(!fs::exists(dest / "Movies") && fs::exists(dest / "IPMissions.hpi"));
    OA_CHECK(screen.handle({Command::play}).command == Command::play);
    OA_CHECK(screen.picked(FolderPick::chosen, dest, {}).command == Command::none);
    OA_CHECK(model.step == Step::ready_to_play && !screen.held());
    OA_CHECK(screen.handle({Command::back}).command == Command::none);
    OA_CHECK(model.parts.empty());
    OA_CHECK(screen.handle({Command::check_copied}).command == Command::none);
    OA_CHECK(model.step == Step::ready_to_play);
    device.free = 100;
    OA_CHECK(screen.picked(FolderPick::chosen, source, {}).command == Command::none);
    complete(screen, model, 32);
    OA_CHECK(model.step == Step::problem && model.problem == Problem::staging_unwritable);
    OA_CHECK(!model.detail.empty() && !fs::exists(dest.parent_path() / "Kingdoms.incoming"));
    OA_CHECK(!fs::exists(dest / "Movies"));
    fs::create_directory(dest.parent_path() / "Kingdoms.incoming");
    OA_CHECK(screen.picked(FolderPick::chosen, source, {}).command == Command::none);
    complete(screen, model, 32);
    OA_CHECK(
        model.step == Step::problem && model.detail == "The incoming game folder is already in use."
    );
    OA_CHECK(fs::is_directory(dest.parent_path() / "Kingdoms.incoming"));
}
} // namespace

int main() {
    const auto root = oa::test::make_scratch_directory("kingdoms-screen");
    const auto source = root / "source";
    archive(source / "data.hpi");
    archive(source / "IPData.hpi");
    archive(source / "IPMissions.hpi");
    archive(source / "Movies" / "intro.bin");
    OA_CHECK(!free_space_at({}, {}).has_value());
    GameFilesHooks space;
    space.free_space = [](void*, const char*, uint64_t*) { return false; };
    OA_CHECK(!free_space_at(space, source).has_value());
    space.free_space = [](void*, const char* path, uint64_t* size) {
        *size = 100;
        return path_from_utf8(path).filename() == "source";
    };
    OA_CHECK(free_space_at(space, source / "sub" / "dir") == 100);
    desktop(root, source);
    close_during_check(root);
    device_copy(root, source);
    // Closing the window during the copy still waits for the checked folder.
    const auto final = root / "closing" / "Kingdoms";
    {
        Device closing;
        view::Model panel;
        panel.offers_copy_yourself = true;
        LocatedInstall answer;
        KingdomsScreen copy(panel, &answer, final, closing.hooks());
        OA_CHECK(copy.open(search));
        OA_CHECK(copy.picked(FolderPick::chosen, source, {}).command == Command::none);
        OA_CHECK(copy.handle({Command::start_copy}).command == Command::none);
    }
    OA_CHECK(kingdoms_presence(final).runtime_accepts);
    OA_CHECK(fs::exists(final / "Movies" / "intro.bin"));
    Device device;
    view::Model model;
    model.offers_copy_yourself = true;
    LocatedInstall selection;
    KingdomsScreen blocked(model, &selection, source / "data.hpi" / "Kingdoms", device.hooks());
    OA_CHECK(blocked.open(search));
    OA_CHECK(blocked.picked(FolderPick::chosen, source, {}).command == Command::none);
    complete(blocked, model, 32);
    OA_CHECK(model.problem == Problem::staging_unwritable && !model.detail.empty());
    archive(source / "boneyards.hpi");
    archive(source / "Maps" / " Adamantine Gate.kmp");
    KingdomsScreen online(model, &selection, root / "online" / "Kingdoms", device.hooks());
    OA_CHECK(online.open(search));
    OA_CHECK(online.picked(FolderPick::chosen, source, {}).command == Command::none);
    if (model.parts.size() == 7) {
        model.parts[2].on = false;
        OA_CHECK(online.handle({Command::redraw}).command == Command::redraw);
        OA_CHECK(model.parts[5].has_switch);
        model.parts[5].on = false;
        OA_CHECK(online.handle({Command::redraw}).command == Command::redraw);
        OA_CHECK(model.copy_bytes == 32);
        model.parts[2].on = true;
        OA_CHECK(online.handle({Command::redraw}).command == Command::redraw);
        OA_CHECK(model.parts[5].on && !model.parts[5].has_switch);
        OA_CHECK(model.copy_bytes == 48 && model.need_bytes == 48);
        complete(online, model, 48);
        OA_CHECK(fs::exists(selection.folder / "Maps" / " Adamantine Gate.kmp"));
    } else {
        OA_CHECK(false);
    }
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
