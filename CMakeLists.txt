# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(open_annihilation VERSION 0.9.12 LANGUAGES C CXX)
# The version's label. A build of a tree whose label is not empty is a
# development build. The label is empty for a release, and for a build the
# maintainer reviews as one; the commit after a release sets it back to "dev"
# and raises the version.
set(OA_VERSION_LABEL "")
# A target that links one static library both directly and through
# another library gets it once on its link line, in dependency order, rather
# than once for each path that reaches it. The linker then has nothing to
# ignore; a cycle between libraries is still repeated as it needs. CMake
# releases before 3.31 do not read this and keep their default order.
set(CMAKE_LINK_LIBRARIES_STRATEGY REORDER_FREELY)
# The Check build type, the build the test suite is validated in
# (cmake/OaBuildTypes.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaBuildTypes.cmake")
# End-to-end app checks run the real game headless; a loaded machine can
# stretch their wall time several-fold without any extra CPU work.
set(OA_NATIVE_CHECK_TIMEOUT 1800)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(OA_BUILD_PLATFORM "Build the SDL3 image and audio shell" ON)
option(OA_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer; any report stops the process" OFF)
option(OA_REQUIRE_GAME "Fail configuration when oa-game cannot be built" OFF)
option(OA_SELF_CHECKS "Build the game's self-checks, the --check-* options the native checks run" ON)
include(CTest)
# The native checks run the self-checks, so a build without them builds no
# tests.
if(BUILD_TESTING AND NOT OA_SELF_CHECKS)
  message(FATAL_ERROR "OA_SELF_CHECKS=OFF leaves out the self-checks the tests run; "
    "configure it with -DBUILD_TESTING=OFF")
endif()
find_package(ZLIB REQUIRED)
# SDL3, for the game, its shell and the tests that open a window; found here,
# before the targets and tests below that ask whether it was.
if(OA_BUILD_PLATFORM)
  find_package(SDL3 3.2 CONFIG REQUIRED)
endif()
# FreeType and the fonts text outside the game's own fonts is drawn with,
# from tools/bootstrap_text_fonts.py (cmake/OaTextFonts.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaTextFonts.cmake")
# AccessKit, the screen-reader bridge (cmake/OaAccessKit.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaAccessKit.cmake")
# The registries the game ships with, copied beside it (cmake/OaRegistries.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaRegistries.cmake")
# Classic, packed beside the game. A cross build uses OA_HOST_OA_TOOL
# (cmake/OaBrains.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaBrains.cmake")

# OA_GAME_DIR, the installed game the game-data tests and native checks read,
# and the helpers that register those tests (cmake/OaGameData.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaGameData.cmake")
# OA_KINGDOMS_GAME_DIR and OA_KINGDOMS_CORPUS_DIR, and the helpers that
# register Kingdoms game-data tests and native checks
# (cmake/OaKingdomsGameData.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaKingdomsGameData.cmake")
# oa_add_game_start, which registers a game oa-game can start, and Total
# Annihilation's own start: the game the program plays when --game names no
# other (cmake/OaGameStarts.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaGameStarts.cmake")
oa_add_game_start(totala)
# OA_DEMO_INSTALLER, the installer of the Total Annihilation demo (1997) the
# demo installer tests read (cmake/OaDemoInstaller.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaDemoInstaller.cmake")
# oa-test-support, the headers test programs share: OA_CHECK, the check a
# test makes in place of assert(), kept in every build type (oa/test/check.hpp),
# make_scratch_directory(), a temporary directory no other run shares
# (oa/test/scratch_directory.hpp), zip archives built field by field
# (oa/test/raw_zip.hpp, which needs ZLIB::ZLIB), and a recording, a `.tad`
# and a `.oademo` past the 512 MiB a whole read takes (oa/test/large_replay.hpp,
# which needs oa-formats-oademo and oa-base-zstd), in tests/support/include.
add_library(oa-test-support INTERFACE)
add_library(oa::test::support ALIAS oa-test-support)
target_include_directories(oa-test-support INTERFACE "${CMAKE_CURRENT_LIST_DIR}/tests/support/include")
target_compile_features(oa-test-support INTERFACE cxx_std_20)
# What a test match asks of its application, done the plain way
# (oa/test/match_services.hpp), and a handle that stays on one projectile
# from tick to tick (oa/test/projectile_handle.hpp).
add_library(oa-test-match INTERFACE)
add_library(oa::test::match ALIAS oa-test-match)
target_link_libraries(oa-test-match INTERFACE oa-test-support oa-sim-match-runtime oa-core-types)
# The processor time a test's own work takes, for bounds a busy machine does
# not stretch (oa/test/processor_time.hpp). The Windows clock is read in its
# own source file, so that no test sees the Windows headers' macros.
if(BUILD_TESTING)
  add_library(oa-test-processor-time STATIC tests/support/src/processor_time.cpp)
  add_library(oa::test::processor_time ALIAS oa-test-processor-time)
  target_include_directories(oa-test-processor-time PUBLIC tests/support/include)
  target_compile_features(oa-test-processor-time PUBLIC cxx_std_20)
  target_link_libraries(oa-test-processor-time PRIVATE oa-options)
endif()

# oa-options, the compile options every target that compiles engine code
# links (cmake/OaOptions.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaOptions.cmake")
# What the platform the game is built for can do: OA_PROCESS_SPAWNING,
# OA_NATIVE_FOLDER_DIALOG, OA_NATIVE_DENSITY_WINDOWS, OA_TOUCH_FIRST and
# OA_SELF_UPDATE (cmake/OaPlatformCapabilities.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaPlatformCapabilities.cmake")
# The sanitizers instrument every target in this tree, not only those that
# link oa-options, and stop at the first report so the test that made it
# fails. oa-options carries the same flags, so the targets of a project that
# adds this engine are instrumented like the engine's when they link
# oa-options. Clang leaves alignment unchecked only in the code
# cmake/sanitizer-ignorelist.txt lists, which reads the packed canonical
# records' fields in place; GCC cannot limit the check that way, so it
# drops it everywhere. Until platform-shims adapts to a sanitizer build,
# run the suite the way the CI sanitizer job does:
#   ASAN_OPTIONS=detect_leaks=0:handle_sigfpe=0 ctest
# platform-shims ends a child with SIGFPE on purpose.
if(OA_SANITIZERS)
  if(MSVC)
    message(FATAL_ERROR "OA_SANITIZERS needs Clang or GCC: this compiler has no UndefinedBehaviorSanitizer")
  endif()
  set(oa_sanitizer_link_flags -fsanitize=address,undefined)
  set(oa_sanitizer_flags ${oa_sanitizer_link_flags} -fno-sanitize-recover=all -fno-omit-frame-pointer)
  if(CMAKE_C_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    list(APPEND oa_sanitizer_flags
      "-fsanitize-ignorelist=${open_annihilation_SOURCE_DIR}/cmake/sanitizer-ignorelist.txt")
  else()
    list(APPEND oa_sanitizer_flags -fno-sanitize=alignment)
    message(STATUS "OA_SANITIZERS: alignment is not checked; only Clang can leave out just the packed-record code")
  endif()
  # A compiler without the sanitizer runtimes would otherwise fail only when
  # the first program links. A failed check is forgotten so the next
  # configuration tries again.
  include(CMakePushCheckState)
  include(CheckCSourceCompiles)
  include(CheckCXXSourceCompiles)
  cmake_push_check_state(RESET)
  list(JOIN oa_sanitizer_flags " " CMAKE_REQUIRED_FLAGS)
  set(CMAKE_REQUIRED_LINK_OPTIONS ${oa_sanitizer_link_flags})
  check_c_source_compiles("int main(void) { return 0; }" OA_SANITIZERS_C_LINKS)
  check_cxx_source_compiles("int main() { return 0; }" OA_SANITIZERS_CXX_LINKS)
  cmake_pop_check_state()
  if(NOT OA_SANITIZERS_C_LINKS OR NOT OA_SANITIZERS_CXX_LINKS)
    unset(OA_SANITIZERS_C_LINKS CACHE)
    unset(OA_SANITIZERS_CXX_LINKS CACHE)
    list(JOIN oa_sanitizer_flags " " oa_sanitizer_flag_text)
    set(oa_sanitizer_ignorelist_note "")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      string(CONCAT oa_sanitizer_ignorelist_note
        "; or the compiler rejected cmake/sanitizer-ignorelist.txt, "
        "which the configure log under CMakeFiles shows")
    endif()
    message(FATAL_ERROR "OA_SANITIZERS: the C or C++ compiler cannot build and link a program with "
      "${oa_sanitizer_flag_text}; install its AddressSanitizer and UndefinedBehaviorSanitizer "
      "runtimes, or configure with a compiler that has them${oa_sanitizer_ignorelist_note}")
  endif()
  add_compile_options(${oa_sanitizer_flags})
  add_link_options(${oa_sanitizer_link_flags})
  target_compile_options(oa-options INTERFACE ${oa_sanitizer_flags})
  target_link_options(oa-options INTERFACE ${oa_sanitizer_link_flags})
endif()

# SDL3 is found here, before any module, so that every directory below links
# the one imported target. A module that also finds it, to configure on its
# own, then reuses that target instead of importing the library again, which
# would put it on a program's link line once for each directory that
# imported it.
if(OA_BUILD_PLATFORM)
  find_package(SDL3 3.2 CONFIG REQUIRED)
endif()

# Wraps add_test so a direct game launch is offline (cmake/OaOfflineGameTests.cmake).
# Included before every subdirectory, which is when those tests are registered.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/OaOfflineGameTests.cmake")

add_subdirectory(src/base/bytes)
add_subdirectory(src/base/fnv1a)
add_subdirectory(src/base/game-loop)
add_subdirectory(src/platform/preferences)
add_subdirectory(src/platform/random)
# The command line follows the shell, below: its header names the shell's
# switch handler, so the library links oa-app-shell-includes.
add_subdirectory(src/app/card)
add_subdirectory(src/app/package-install)
add_subdirectory(src/totala/data/mission-types)
add_subdirectory(src/data/limits)
add_subdirectory(src/data/mission-table)
add_subdirectory(src/data/profile-lines)
add_subdirectory(src/data/languages)
add_subdirectory(src/data/content-bundles)
add_subdirectory(src/data/saves)
add_subdirectory(src/data/registry)
add_subdirectory(src/data/catalogue)
add_subdirectory(src/data/engine-feed)
add_subdirectory(src/data/script-host)
add_subdirectory(src/totala/data/match-rules)
add_subdirectory(src/totala/sim/unit-activation)
add_subdirectory(src/base/game-math)
add_subdirectory(src/base/geometry)
add_subdirectory(src/base/md5)
add_subdirectory(src/base/rand15)
add_subdirectory(src/base/sha256)
# Corrections to exact files of published mods whose data cannot work as
# written (docs/mods/compatibility-shims.md).
add_subdirectory(src/data/content-shims)
add_subdirectory(src/base/zstd)
add_subdirectory(src/base/signing)
add_subdirectory(src/base/text)
add_subdirectory(src/base/layout)
add_subdirectory(src/base/float-precision)
add_subdirectory(src/base/threads)
add_subdirectory(src/totala/core)
add_subdirectory(src/platform)
add_subdirectory(src/platform/xp-runtime)
add_subdirectory(src/platform/win95-runtime)
add_subdirectory(src/platform/steady-clock)
add_subdirectory(src/platform/app-menu)
add_subdirectory(src/platform/text-font)
add_subdirectory(src/platform/job-pool)
add_subdirectory(src/platform/render-probe)
add_subdirectory(src/platform/graphics-preference)
add_subdirectory(src/platform/sound-device)
add_subdirectory(src/platform/locale)
add_subdirectory(src/platform/screen-reader)
add_subdirectory(src/platform/display-modes)
add_subdirectory(src/platform/file-types)
# Total Annihilation folders found where Steam, Heroic, Lutris or Bottles put
# them (docs/installation/steam-deck.md).
add_subdirectory(src/platform/game-installs)
add_subdirectory(src/ui/decoded)
add_subdirectory(src/ui/services)
# The presenter draws characters through this module, so the module exists first.
add_subdirectory(src/ui/glyph-raster)
add_subdirectory(src/totala/present)
add_subdirectory(src/present/colour-vision)
add_subdirectory(src/present/display-tables)
add_subdirectory(src/present/drawing)
add_subdirectory(src/present/effects-shared)
add_subdirectory(src/present/shader-packs)
add_subdirectory(src/present/materials)
add_subdirectory(src/totala/present/model)
add_subdirectory(src/present/model-binding)
add_subdirectory(src/present/model-pipeline)
add_subdirectory(src/present/live-camera)
add_subdirectory(src/present/output)
add_subdirectory(src/present/renderer)
add_subdirectory(src/present/scene)
add_subdirectory(src/totala/ui/frontend-state)
add_subdirectory(src/sim/script-state)
add_subdirectory(src/sim/script-vm)
add_subdirectory(src/sim/unit-script)
add_subdirectory(src/formats/cob)
add_subdirectory(src/formats/smacker)
add_subdirectory(src/media)
add_subdirectory(src/totala/ui/gui-layout)
add_subdirectory(src/totala/ui/gui-input)
add_subdirectory(src/formats/gaf)
add_subdirectory(src/formats/gif)
add_subdirectory(src/formats/fnt)
add_subdirectory(src/formats/png)
add_subdirectory(src/formats/apng)
add_subdirectory(src/formats/pe)
add_subdirectory(src/formats/oascript)
add_subdirectory(src/formats/oamod)
add_subdirectory(src/formats/oamut)
add_subdirectory(src/formats/oabrain)
add_subdirectory(src/formats/oakeys)
add_subdirectory(src/formats/oann)
add_subdirectory(src/data/neural)
add_subdirectory(src/formats/json)
add_subdirectory(src/formats/url)
add_subdirectory(src/data/mod-profile)
add_subdirectory(src/data/enhanced-mode)
add_subdirectory(src/app/battle-benchmark)
add_subdirectory(src/app/benchmark-suite)
add_subdirectory(src/data/map-pack)
add_subdirectory(src/data/mutator-library)
add_subdirectory(src/data/key-library)
add_subdirectory(src/data/input-actions)
add_subdirectory(src/data/brain-facts)
add_subdirectory(src/data/brain-library)
add_subdirectory(src/data/map-fit)
add_subdirectory(src/data/pe-icon)
add_subdirectory(src/formats/zip)
add_subdirectory(src/formats/lzma)
add_subdirectory(src/formats/inno-setup)
add_subdirectory(src/formats/udif)
add_subdirectory(src/formats/hfsplus)
add_subdirectory(src/formats/xar)
add_subdirectory(src/formats/cpio)
add_subdirectory(src/formats/installshield)
add_subdirectory(src/sim/sprite-animation)
add_subdirectory(src/formats/tnt)
add_subdirectory(src/formats/ota)
add_subdirectory(src/sim/order-scheduler)
add_subdirectory(src/sim/particle-steps)
add_subdirectory(src/totala/sim/simulation-state)
add_subdirectory(src/totala/sim/unit-spawn)
add_subdirectory(src/sim/unit-slots-shared)
add_subdirectory(src/totala/sim/ballistics)
add_subdirectory(src/sim/build-site)
add_subdirectory(src/sim/ai-shared)
add_subdirectory(src/totala/sim/combat-state)
add_subdirectory(src/formats/tdf)
add_subdirectory(src/sim/script-checksum)
add_subdirectory(src/formats/soft-mutator)
add_subdirectory(src/totala/data/unit-definitions)
add_subdirectory(src/formats/objects3d)
add_subdirectory(src/sim/piece-query)
add_subdirectory(src/totala/sim/model-runtime)
add_subdirectory(src/totala/sim/gameplay-input)
add_subdirectory(src/sim/occupancy-shared)
add_subdirectory(src/sim/particles-shared)
add_subdirectory(src/sim/projectiles-shared)
add_subdirectory(src/totala/sim/spatial-state)
add_subdirectory(src/sim/sight)
add_subdirectory(src/totala/sim/visibility-state)
add_subdirectory(src/totala/sim/map-runtime)
add_subdirectory(src/sim/feature-lists)
add_subdirectory(src/sim/features-shared)
add_subdirectory(src/sim/match-records)
add_subdirectory(src/totala/sim/feature-runtime)
add_subdirectory(src/sim/air-flight-shared)
add_subdirectory(src/totala/sim/unit-movement)
add_subdirectory(src/sim/meteor)
add_subdirectory(src/sim/occupy)
add_subdirectory(src/totala/sim/world-environment)
add_subdirectory(src/sim/movement-grid)
add_subdirectory(src/totala/sim/ground-orders)
add_subdirectory(src/sim/air-goal-shared)
add_subdirectory(src/totala/sim/air)
add_subdirectory(src/data/save-bank)
add_subdirectory(src/data/save-orders)
add_subdirectory(src/totala/data/persist)
add_subdirectory(src/sim/victory)
add_subdirectory(src/data/mission-bind)
add_subdirectory(src/totala/sim/scenario)
add_subdirectory(src/data/campaign-file)
add_subdirectory(src/totala/data/campaign)
add_subdirectory(src/sim/unit-events)
add_subdirectory(src/sim/unit-tests-shared)
add_subdirectory(src/totala/sim/unit-health)
add_subdirectory(src/totala/sim/weapon-execution)
add_subdirectory(src/totala/sim/match-runtime)
add_subdirectory(src/totala/sim/ai)
add_subdirectory(src/sim/brains)
add_subdirectory(src/totala/sim/unit-effects)
add_subdirectory(src/sim/debris-pool)
add_subdirectory(src/totala/sim/effect-particles)
add_subdirectory(src/sim/selection/shared)
add_subdirectory(src/totala/sim/selection)
add_subdirectory(src/totala/sim/mission-units)
add_subdirectory(src/totala/sim/messages)
add_subdirectory(src/totala/sim/speed)
add_subdirectory(src/sim/profile)
add_subdirectory(src/totala/sim/detection)
add_subdirectory(src/sim/trace)
add_subdirectory(src/sim/state-hash)
add_subdirectory(src/ui/label-table)
add_subdirectory(src/ui/range-rings)
add_subdirectory(src/ui/order-marks)
add_subdirectory(src/ui/traffic-readout)
add_subdirectory(src/totala/ui/hud)
add_subdirectory(src/totala/ui/frontend)
add_subdirectory(src/totala/ui/campaign)
add_subdirectory(src/totala/ui/console)
add_subdirectory(src/ui/display-layout)
# The gamepad controls' model (docs/controllers.md).
add_subdirectory(src/ui/pad-controls)
# Anti-aliased painting into an RGBA canvas, and the gamepad's glyphs.
add_subdirectory(src/ui/paint)
# The touch controls' gesture recogniser and model (docs/touch-controls.md).
add_subdirectory(src/ui/touch-gestures)
add_subdirectory(src/ui/touch-hud)
# Chords: letters, key positions, names and how an event matches.
add_subdirectory(src/ui/key-bindings)
# The key editor: the list of every rebindable action.
add_subdirectory(src/ui/key-editor)
add_subdirectory(src/ui/photo-panel)
add_subdirectory(src/ui/game-files)
# The in-engine game folder chooser's model.
add_subdirectory(src/ui/folder-chooser)
# Choose a game, before either game is playing. The menu medallions share its
# key, pad and target-size steps, so this library comes first.
add_subdirectory(src/ui/game-picker)
# The game switch between the shell and the running game, with no SDL.
add_subdirectory(src/ui/game-switch)
# The game switch's screens: the question and the Games section.
add_subdirectory(src/ui/settings)
# The Library's model: packages to get and installed, search and queue lines.
add_subdirectory(src/ui/library)
# The playback bar along the foot of a replay.
add_subdirectory(src/ui/replay-viewer)
# The Library's replay shelf: a Recordings folder's index, marks and rows.
add_subdirectory(src/ui/replay-shelf)
# The first-run setup: language, online features and the OA buttons.
add_subdirectory(src/ui/first-run)
add_subdirectory(src/ui/screen-registry)
add_subdirectory(src/totala/sim/session)
if(TARGET oa-media-intro-player)
  add_executable(oa-intro src/media/intro_main.cpp)
  target_link_libraries(oa-intro PRIVATE oa-media-intro-player oa-options)
endif()

add_subdirectory(src/formats/sqsh)
add_subdirectory(src/formats/hpi)
add_subdirectory(src/data/defs-shared)
add_subdirectory(src/data/move-classes)
add_subdirectory(src/data/feature-defs)
add_subdirectory(src/totala/data/defs)
add_subdirectory(src/totala/data/field-schema)
add_subdirectory(src/data/mutation-rules)
add_subdirectory(src/data/mutators)
add_subdirectory(src/data/mutator-import)
add_subdirectory(src/totala/present/world-renderer)
add_subdirectory(src/present/gpu-world)
add_subdirectory(src/present/card-scene)
add_subdirectory(src/present/unit-playout)
add_subdirectory(src/present/photo)
add_subdirectory(src/present/minimap-movie)
add_subdirectory(src/totala/ui/frontend-renderer)
add_subdirectory(src/ui/kit)
add_subdirectory(src/ui/engine-settings)
add_subdirectory(src/audio)
# The app's headers: its extension table, Runtime and the other headers an
# extension compiles against.
add_library(oa-app-headers INTERFACE)
add_library(oa::app::headers ALIAS oa-app-headers)
target_include_directories(oa-app-headers INTERFACE src/totala/app/include)
# OA_SELF_CHECKS is 1 when the game holds its self-checks (app.hpp).
target_compile_definitions(oa-app-headers INTERFACE "OA_SELF_CHECKS=$<BOOL:${OA_SELF_CHECKS}>")
# app.hpp and render_policy.hpp include the engine settings' header,
# runtime.hpp the gamepad controls' model and, through brain_seats.hpp, the
# brain library's folder name, game_directory.hpp the found installs' header,
# the paths' UTF-8 spellings and the content choice, and extension.hpp the UI
# kit's headers and the registrations of Settings pages, kit screens, notices
# and prompts.
target_link_libraries(oa-app-headers INTERFACE oa-base-rand15 oa-base-sha256 oa-data-languages oa-data-limits
  oa-data-mod-profile oa-data-enhanced-mode oa-data-brain-library oa-ui-engine-settings oa-ui-pad-controls
  oa-platform-game-installs oa-platform-shims oa-ui-kit oa-ui-screen-registry
  oa-data-content-bundles)
# The shared mod profile loader (src/app/mod-profile): a folder's oamod.yaml,
# the settings it binds, and the --mod and --print-profile options. One
# loader for every game. Total Annihilation's archive discovery is
# discovery_plan_of in oa/app/mod_profile_loader.hpp. The Library's summary
# of a mod folder stays in the game-directory library. That library is
# created first: the loader's test links it, and its own link waits until
# the loader exists.
add_library(oa-app-game-directory src/totala/app/game_directory.cpp src/totala/app/demo_installer.cpp
  src/totala/app/mod_summary.cpp)
add_library(oa::app::game_directory ALIAS oa-app-game-directory)
add_subdirectory(src/app/mod-profile)
# The Total Annihilation header includes the shared loader, so a target that
# includes that header needs this directory.
target_link_libraries(oa-app-headers INTERFACE oa-app-mod-profile)
# oa-game's command line, which the option tests parse without a running app.
add_library(oa-app-game-options src/totala/app/startup.cpp)
add_library(oa::app::game_options ALIAS oa-app-game-options)
target_link_libraries(oa-app-game-options PUBLIC oa-app-headers)
target_link_libraries(oa-app-game-options PUBLIC oa-ui-frontend-renderer oa-ui-frontend-state oa-sim-scenario
  oa-ui-screen-registry oa-platform-preferences oa-app-mod-profile
  PRIVATE oa-app-bench oa-app-benchmark-suite oa-app-package-install oa-platform-job-pool
  oa-platform-display-modes oa-options oa-data-content-bundles oa-data-mutators oa-base-signing
  oa-present-minimap-movie)
# oa-game's game folder: --game-dir, the remembered folder, a folder found
# where Steam, Heroic or Lutris put it, or the folder dialog's choice, the
# installation checks, and the installer of the Total Annihilation demo
# (1997) recognised and its archive unpacked. The library itself is created
# above, before the shared loader's test.
target_link_libraries(oa-app-game-directory PUBLIC oa-app-headers oa-base-sha256 oa-platform-preferences
  oa-app-mod-profile oa-platform-game-installs oa-data-content-bundles
  PRIVATE oa-formats-hpi oa-formats-pe oa-formats-zip oa-formats-installshield oa-formats-png
  oa-platform-shims oa-options)
# Bringing the player's game files into the game's own storage, with no SDL:
# the files copied and left out, the name check, the plan, the space it
# needs, the listing and the copy on worker threads, the state file, the
# commit and recovery, and the additions and removals of the management
# state (game_files_import.hpp, docs/game-files.md). The managed copy of a
# base game and its expansions, and the source reader an installer
# implements, are content_copy.hpp.
add_library(oa-app-game-files src/totala/app/game_files_import.cpp src/totala/app/game_files_scan.cpp
  src/totala/app/game_files_run.cpp src/totala/app/game_files_state.cpp src/totala/app/content_copy.cpp
  src/totala/app/windows_installer.cpp src/totala/app/disk_image_source.cpp src/totala/app/macos_installer.cpp)
add_library(oa::app::game_files ALIAS oa-app-game-files)
target_link_libraries(oa-app-game-files PUBLIC oa-app-headers oa-app-game-directory oa-app-mod-profile
  oa-base-threads oa-data-content-bundles PRIVATE oa-formats-zip oa-formats-inno-setup oa-formats-udif
  oa-formats-hfsplus oa-formats-xar oa-formats-cpio oa-formats-hpi oa-base-sha256 oa-platform-preferences
  oa-platform-shims oa-platform-game-installs oa-app-shell-user-folder oa-app-package-install oa-options)
# Deciding which folder to play, the screen it opens and its native check
# use the same game files and model as the app, without a window.
add_library(oa-app-kingdoms-files src/totala/app/kingdoms_start.cpp src/totala/app/kingdoms_screen.cpp
  src/totala/app/kingdoms_check.cpp)
add_library(oa::app::kingdoms_files ALIAS oa-app-kingdoms-files)
target_link_libraries(oa-app-kingdoms-files PUBLIC oa-app-game-files oa-ui-game-files
  oa-app-shell-user-folder oa-app-shell-game oa-app-netgame-options PRIVATE oa-options)

add_subdirectory(src/app/game-files)
# The player's folder, the renderer records and their files live in the app
# shell (src/app/shell). The game shows a folder in the system's file
# manager itself (user_folder_open.cpp, oa-app-shell-folder-open).
# The last mutator set of each setup, and the crash record kept beside the
# preferences file while a match with mutators runs. A set is the canonical
# loadout text (mutators_memory.hpp). The game reads it at start.
add_subdirectory(src/app/mutators-memory)
target_link_libraries(oa-app-headers INTERFACE oa-app-mutators-memory)
# A headless match between two brains. Its own module (src/app/brain-match)
# so both games can link the printers.
add_subdirectory(src/app/brain-match)
target_link_libraries(oa-app-game-options PRIVATE oa-app-brain-match)
# World shots, the pictures of the whole map a brain match writes: the ticks
# that take one, the scale a map is pictured at, the reduction of map pixels
# into the picture, and the files' names and index lines (world_shots.hpp).
add_library(oa-app-world-shots src/totala/app/world_shots.cpp)
add_library(oa::app::world_shots ALIAS oa-app-world-shots)
target_link_libraries(oa-app-world-shots PUBLIC oa-app-headers PRIVATE oa-options)
target_link_libraries(oa-app-game-options PRIVATE oa-app-world-shots)
# A Brain Lab match: its setup and setup file, when it ends, and the lines a
# headless one prints (brain_lab.hpp); the setup's window and its map's
# preview (brain_lab_setup.hpp); a windowed one's streams
# (brain_lab_streams.hpp), the unit inspector's rows (brain_lab_inspector.hpp),
# the editor's files and buffers (brain_lab_editor.hpp) and the panels that
# show them (brain_lab_panels.hpp), the editor's contents among them
# (brain_lab_editor_view.cpp).
add_library(oa-app-brain-lab src/totala/app/brain_lab.cpp src/totala/app/brain_lab_setup.cpp
  src/totala/app/brain_lab_streams.cpp src/totala/app/brain_lab_inspector.cpp src/totala/app/brain_lab_panels.cpp
  src/totala/app/brain_lab_editor.cpp src/totala/app/brain_lab_editor_view.cpp)
add_library(oa::app::brain_lab ALIAS oa-app-brain-lab)
target_link_libraries(oa-app-brain-lab PUBLIC oa-app-headers oa-ui-kit
  PRIVATE oa-ui-map-previews oa-formats-oabrain oa-formats-oascript oa-data-brain-library
  oa-data-script-host oa-platform-shims oa-options)
# One reader of an installed brain's package and one resolver of its seat, for
# both games (src/app/brain-package).
add_subdirectory(src/app/brain-package)
# Brains seated on this machine's computer players (brain_seats.hpp).
add_library(oa-app-brain-seats src/totala/app/brain_seats.cpp)
add_library(oa::app::brain_seats ALIAS oa-app-brain-seats)
target_link_libraries(oa-app-brain-seats PUBLIC oa-app-headers oa-app-brain-package oa-sim-brains
  oa-formats-oabrain oa-data-brain-library oa-data-match-rules PRIVATE oa-formats-zip
  oa-platform-shims oa-options)
# The players' build pages, one reader for the brains' menus and the HUD
# (build_menu_pages.hpp).
add_library(oa-app-build-menus src/totala/app/build_menu_pages.cpp)
add_library(oa::app::build_menus ALIAS oa-app-build-menus)
target_include_directories(oa-app-build-menus PUBLIC src/totala/app/include)
target_compile_features(oa-app-build-menus PUBLIC cxx_std_20)
target_link_libraries(oa-app-build-menus PUBLIC oa-data-defs oa-ui-gui-layout oa-ui-hud)
if(BUILD_TESTING)
  add_executable(oa-app-build-menus-test src/totala/app/build_menu_pages_test.cpp)
  target_link_libraries(oa-app-build-menus-test PRIVATE oa-app-build-menus oa-base-text
    oa-test-support)
  add_test(NAME app-build-menus COMMAND oa-app-build-menus-test)
endif()
# A check match that seats one brain and does not tick (brain_check.hpp).
add_library(oa-app-brain-check src/totala/app/brain_check.cpp)
add_library(oa::app::brain_check ALIAS oa-app-brain-check)
target_link_libraries(oa-app-brain-check PUBLIC oa-app-headers oa-app-brain-seats
  oa-app-build-menus
  oa-app-game-directory oa-sim-brains oa-sim-match-runtime oa-sim-ai oa-sim-combat-state
  oa-sim-map-runtime oa-sim-unit-spawn-runtime oa-data-defs oa-data-defs-assets
  oa-data-unit-definitions oa-data-brain-facts oa-formats-hpi oa-formats-oamut oa-formats-tnt
  PRIVATE oa-options)
target_compile_definitions(oa-app-brain-check PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
# Chat a computer seat on this machine reads and sends (seat_chat.hpp).
add_library(oa-app-seat-chat src/totala/app/seat_chat.cpp)
add_library(oa::app::seat_chat ALIAS oa-app-seat-chat)
target_link_libraries(oa-app-seat-chat PUBLIC oa-app-headers oa-sim-messages oa-core-types
  PRIVATE oa-options)
# A mod profile's display rules as the records and decisions of the modules
# that carry them out (view_rules.hpp).
add_library(oa-app-view-rules src/totala/app/view_rules.cpp src/totala/app/move_formation.cpp
  src/totala/app/player_mutes.cpp)
add_library(oa::app::view_rules ALIAS oa-app-view-rules)
target_link_libraries(oa-app-view-rules PUBLIC oa-app-headers oa-data-mod-profile oa-sim-match-runtime
  oa-ui-frontend-state oa-present-world-renderer oa-ui-engine-settings
  PRIVATE oa-ui-frontend-multiplayer oa-ui-key-bindings oa-options)
if(BUILD_TESTING)
  add_executable(oa-app-view-rules-test src/totala/app/view_rules_test.cpp)
  target_link_libraries(oa-app-view-rules-test PRIVATE oa-app-view-rules oa-test-support oa-options)
  add_test(NAME app-view-rules COMMAND oa-app-view-rules-test)
  add_executable(oa-app-gui-actions-test src/totala/app/gui_actions_test.cpp src/totala/app/gui_actions.cpp)
  target_link_libraries(oa-app-gui-actions-test PRIVATE oa-data-input-actions oa-test-support oa-options)
  add_test(NAME app-gui-actions COMMAND oa-app-gui-actions-test)
  # The commands the key editor offers here, against the key tables and the code that reads them.
  add_executable(oa-app-action-use-test src/totala/app/action_use_test.cpp)
  target_link_libraries(oa-app-action-use-test PRIVATE oa-data-input-actions oa-ui-key-bindings
    oa-ui-key-editor oa-test-support oa-options)
  add_test(NAME app-action-use COMMAND oa-app-action-use-test "${CMAKE_CURRENT_SOURCE_DIR}")
  add_executable(oa-app-menu-reading-order-test src/totala/app/menu_reading_order_test.cpp
    src/totala/app/menu_reading_order.cpp)
  target_link_libraries(oa-app-menu-reading-order-test PRIVATE oa-app-headers oa-test-support)
  add_test(NAME app-menu-reading-order COMMAND oa-app-menu-reading-order-test)
  add_executable(oa-app-spoken-rules-test src/totala/app/spoken_rules_test.cpp src/totala/app/spoken_rules.cpp)
  target_link_libraries(oa-app-spoken-rules-test PRIVATE oa-app-headers oa-data-languages
    oa-platform-screen-reader oa-test-support oa-options)
  add_test(NAME app-spoken-rules COMMAND oa-app-spoken-rules-test)
  add_executable(oa-app-control-names-test src/totala/app/control_names_test.cpp src/totala/app/control_names.cpp)
  target_link_libraries(oa-app-control-names-test PRIVATE oa-app-headers oa-ui-gui-layout
    oa-test-support oa-test-game-data oa-formats-hpi)
  oa_add_game_data_test(app-control-names oa-app-control-names-test)
  add_executable(oa-app-tag-actions-test src/totala/app/tag_actions_test.cpp src/totala/app/tag_actions.cpp)
  target_link_libraries(oa-app-tag-actions-test PRIVATE oa-data-defs oa-ui-key-bindings
    oa-test-support oa-options)
  add_test(NAME app-tag-actions COMMAND oa-app-tag-actions-test)
  # A saved photo offered to the clipboard, through a hook that stands in for it.
  add_executable(oa-app-photo-clipboard-test
    src/totala/app/photo_clipboard_test.cpp src/totala/app/photo_clipboard.cpp src/totala/app/photo_writer.cpp)
  target_link_libraries(oa-app-photo-clipboard-test PRIVATE oa-formats-png oa-present-photo
    SDL3::SDL3 oa-test-support oa-options)
  add_test(NAME app-photo-clipboard COMMAND oa-app-photo-clipboard-test)
endif()
# The app shell embeds the window icons and holds the services that moved
# out of this file.
# The processor's picture of the renderer host's known pattern. It stays
# with the game so the shared shell does not include the world renderer.
# It is built before the shell, whose tests link it.
add_library(oa-app-render-pattern src/totala/app/render_pattern.cpp)
add_library(oa::app::render_pattern ALIAS oa-app-render-pattern)
target_link_libraries(oa-app-render-pattern PRIVATE oa-present-world-renderer oa-options)
add_subdirectory(src/app/shell)
add_subdirectory(src/app/battle-card)
target_link_libraries(oa-app-headers INTERFACE oa-app-shell-includes)
# The OA layer: Open Annihilation's own screens over a game, through the
# shell's two records (oa-app-shell-game-surface), so it comes after the shell.
add_subdirectory(src/ui/oa-layer)
# The command line's header names the shell switch handler. Added here, once
# oa-app-shell-includes exists, and linked onto the option library above.
add_subdirectory(src/totala/app/command-line)
target_link_libraries(oa-app-game-options PUBLIC oa-app-command-line)
# The parts of --bench that hold no game (bench.hpp): its view file, the
# spread of the times it measures and the lines it prints, with the stage
# timers the match frame marks (bench_timers.hpp), off outside a bench.
add_library(oa-app-bench src/totala/app/bench.cpp)
add_library(oa::app::bench ALIAS oa-app-bench)
target_include_directories(oa-app-bench PUBLIC src/totala/app)
target_link_libraries(oa-app-bench PUBLIC oa-data-enhanced-mode oa-present-card-scene-includes
  PRIVATE oa-platform-shims oa-options)
if(BUILD_TESTING)
  add_executable(oa-app-stage-view-test src/totala/app/stage_view_test.cpp)
  target_link_libraries(oa-app-stage-view-test PRIVATE oa-test-support oa-options)
  add_test(NAME app-stage-view COMMAND oa-app-stage-view-test)
  # A formation line's values and refusals, and its units at the map pixels
  # the place lines a generator writes for them name.
  add_executable(oa-app-stage-formation-test src/totala/app/stage_formation_test.cpp)
  target_link_libraries(oa-app-stage-formation-test PRIVATE oa-test-support oa-options)
  add_test(NAME app-stage-formation COMMAND oa-app-stage-formation-test)
  add_executable(oa-app-showcase-tour-test src/totala/app/showcase_tour_test.cpp)
  target_link_libraries(oa-app-showcase-tour-test PRIVATE oa-test-support oa-options)
  add_test(NAME app-showcase-tour COMMAND oa-app-showcase-tour-test)
  add_executable(oa-app-battle-counts-test src/totala/app/battle_counts_test.cpp)
  target_link_libraries(oa-app-battle-counts-test PRIVATE oa-core-types oa-test-support oa-options)
  add_test(NAME app-battle-counts COMMAND oa-app-battle-counts-test)
  # A view file's keys, its refusals and its stage taken from its folder;
  # the spread of a measure, its percentiles and slowest 1%; the MEASURE
  # and STAGE lines; and the stage timers, which sum nothing while off.
  add_executable(oa-app-bench-test src/totala/app/bench_test.cpp)
  target_link_libraries(oa-app-bench-test PRIVATE oa-app-bench oa-platform-shims oa-test-support
    oa-options)
  add_test(NAME app-bench COMMAND oa-app-bench-test)
endif()
# The render policy, the memory guard, the renderers' selection and the
# settings dialog's renderer picture live in the app shell
# (oa-app-shell-render-policy).
# The provisional renderer seam and classic projection proof. The optional
# GPU renderer creates an offscreen SDL device; no graphics API is linked.
add_library(oa-app-renderer-projection src/totala/app/renderer_projection.cpp)
add_library(oa::app::renderer_projection ALIAS oa-app-renderer-projection)
add_library(oa-app-renderer-water src/totala/app/renderer_water.cpp)
add_library(oa::app::renderer_water ALIAS oa-app-renderer-water)
target_include_directories(oa-app-renderer-water PUBLIC src/totala/app)
target_link_libraries(oa-app-renderer-water PUBLIC oa-formats-tnt oa-present-card-scene-includes
  PRIVATE oa-options)
if(BUILD_TESTING)
  add_executable(oa-app-renderer-water-test src/totala/app/renderer_water_test.cpp)
  target_link_libraries(oa-app-renderer-water-test PRIVATE oa-app-renderer-water oa-test-support oa-options)
  add_test(NAME app-renderer-water COMMAND oa-app-renderer-water-test)
  set_tests_properties(app-renderer-water PROPERTIES TIMEOUT 60)
endif()
add_library(oa-app-renderer-effects src/totala/app/renderer_effects.cpp src/totala/app/renderer_effect_sources.cpp
  src/totala/app/renderer_effect_events.cpp)
add_library(oa::app::renderer_effects ALIAS oa-app-renderer-effects)
target_include_directories(oa-app-renderer-effects PUBLIC src/totala/app)
target_link_libraries(oa-app-renderer-effects PUBLIC oa-sim-match-runtime oa-platform-job-pool
  PRIVATE oa-options)
if(BUILD_TESTING)
  foreach(oa_effect_part effects effect_sources effect_events)
    add_executable(oa-app-renderer-${oa_effect_part}-test src/totala/app/renderer_${oa_effect_part}_test.cpp)
    target_link_libraries(oa-app-renderer-${oa_effect_part}-test PRIVATE oa-app-renderer-effects oa-test-support oa-options)
    string(REPLACE "_" "-" oa_effect_check "${oa_effect_part}")
    add_test(NAME app-renderer-${oa_effect_check} COMMAND oa-app-renderer-${oa_effect_part}-test)
  endforeach()
endif()
target_include_directories(oa-app-renderer-projection PUBLIC src/totala/app)
target_link_libraries(oa-app-renderer-projection PRIVATE oa-options)
if(BUILD_TESTING)
  add_executable(oa-app-renderer-projection-test src/totala/app/renderer_projection_test.cpp)
  target_link_libraries(oa-app-renderer-projection-test PRIVATE oa-app-renderer-projection oa-test-support oa-options)
  add_test(NAME app-renderer-projection COMMAND oa-app-renderer-projection-test)
endif()
# The experimental live camera and persistent GPU renderer are available in
# normal builds; their native check remains part of OA_SELF_CHECKS.
if(OA_BUILD_PLATFORM)
  target_link_libraries(oa-app-renderer-effects PUBLIC SDL3::SDL3)
  # The scene's fragment stage as text, which a graphics pack's unit shader
  # is compiled inside (renderer_live_pack_shaders.hpp).
  set(oa_standard_unit_stage "${CMAKE_CURRENT_BINARY_DIR}/generated/standard_unit_stage.cpp")
  add_custom_command(OUTPUT "${oa_standard_unit_stage}"
    COMMAND ${CMAKE_COMMAND} "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/shaders/live_scene_fragment.glsl"
      "-DOUTPUT=${oa_standard_unit_stage}" "-DFUNCTION=standard_unit_stage"
      "-DNAMESPACE=oa::app::renderer_live_gpu"
      "-DHEADER=${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/renderer_live_pack_shaders.hpp"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/OaEmbedText.cmake"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/shaders/live_scene_fragment.glsl"
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/OaEmbedText.cmake"
    VERBATIM)
  add_library(oa-app-renderer-live
    src/totala/app/renderer_live_gpu.cpp src/totala/app/renderer_live_lights.cpp src/totala/app/renderer_live_models.cpp
    src/totala/app/renderer_live_overlay.cpp src/totala/app/renderer_live_pack_shaders.cpp
    src/totala/app/renderer_live_scene.cpp
    src/totala/app/renderer_proof_scene.cpp
    "${oa_standard_unit_stage}")
  add_library(oa::app::renderer_live ALIAS oa-app-renderer-live)
  target_include_directories(oa-app-renderer-live PUBLIC src/totala/app)
  target_link_libraries(oa-app-renderer-live PUBLIC SDL3::SDL3 oa-app-headers
    oa-present-live-camera
    oa-present-card-scene oa-formats-tnt oa-app-renderer-water oa-platform-job-pool
    oa-app-renderer-effects
    oa-present-shader-packs
    PRIVATE oa-app-card-transform oa-present oa-present-photo oa-present-scene oa-present-effects-shared oa-sim-visibility-state
    oa-base-float-precision oa-platform-render-probe oa-ui-hud oa-options
    oa-formats-hpi oa-formats-gaf oa-formats-objects3d oa-present-world-renderer
    oa-sim-model-runtime)
  if(BUILD_TESTING)
    foreach(oa_live_part scene gpu lights overlay picking)
      add_executable(oa-app-renderer-live-${oa_live_part}-test
        src/totala/app/renderer_live_${oa_live_part}_test.cpp)
      target_link_libraries(oa-app-renderer-live-${oa_live_part}-test PRIVATE
        oa-app-renderer-live oa-test-support oa-options)
      add_test(NAME app-renderer-live-${oa_live_part}
        COMMAND oa-app-renderer-live-${oa_live_part}-test)
      set_tests_properties(app-renderer-live-${oa_live_part} PROPERTIES TIMEOUT 60)
    endforeach()
    set_tests_properties(app-renderer-live-gpu PROPERTIES SKIP_RETURN_CODE 77)
    # The scene's Debug build runs its cases about eight times slower than
    # Check: 218 s against 26 s alone in the Visual Studio lane, which a
    # full run stretches about 2.4 times. Debug gets three times
    # the limit; every other build keeps 60 s.
    set_tests_properties(app-renderer-live-scene PROPERTIES TIMEOUT $<IF:$<CONFIG:Debug>,180,60>)
    # These draw frames planned as the game plans them (live_scene_test_inputs.hpp).
    foreach(oa_live_part scene gpu picking)
      target_sources(oa-app-renderer-live-${oa_live_part}-test PRIVATE src/totala/app/world_draws.cpp)
      target_link_libraries(oa-app-renderer-live-${oa_live_part}-test PRIVATE oa-present-model
        oa-present-gpu-world oa-sim-effect-particles oa-sim-model-runtime oa-present-world-renderer
        oa-formats-gaf oa-present-shader-packs)
    endforeach()
    # The scene's terrain is held to the simulation's own ground.
    target_link_libraries(oa-app-renderer-live-scene-test PRIVATE oa-sim-unit-movement
      oa-app-ta-render-profile)
    # The overlay is held to the painters' own blends and text.
    target_link_libraries(oa-app-renderer-live-overlay-test PRIVATE oa-present
      oa-ui-frontend-renderer)
    # The installed face a Full 3D frame packs into the card's model pages.
    # The picture bind that reads the player's Graphics folder is the
    # shell's (oa-app-shell-picture-replacements), with its test.
    add_executable(oa-app-renderer-live-card-picture-test
      src/totala/app/renderer_live_card_picture_test.cpp src/totala/app/world_draws.cpp)
    target_link_libraries(oa-app-renderer-live-card-picture-test PRIVATE
      oa-app-renderer-live oa-present-gpu-world oa-present-model oa-sim-effect-particles
      oa-present-world-renderer oa-formats-gaf oa-present-shader-packs oa-test-support oa-options)
    add_test(NAME app-renderer-live-card-picture
      COMMAND oa-app-renderer-live-card-picture-test)
    set_tests_properties(app-renderer-live-card-picture PROPERTIES TIMEOUT 60)
    # The reference pack shaders run by the live renderer on a graphics
    # card and read back; skipped where SDL opens no device.
    add_executable(oa-app-renderer-live-pack-shaders-test
      src/totala/app/renderer_live_pack_shaders_test.cpp)
    target_link_libraries(oa-app-renderer-live-pack-shaders-test PRIVATE
      oa-app-renderer-live oa-present-shader-packs oa-test-support oa-options)
    target_compile_definitions(oa-app-renderer-live-pack-shaders-test PRIVATE
      "OA_EXAMPLE_SHADERS=\"${CMAKE_CURRENT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units/shaders\"")
    add_test(NAME app-renderer-live-pack-shaders
      COMMAND oa-app-renderer-live-pack-shaders-test)
    set_tests_properties(app-renderer-live-pack-shaders PROPERTIES TIMEOUT 60
      SKIP_RETURN_CODE 77)
    # The bands of shade rows the Full tier and the turned view cut a lit
    # building's faces into (renderer_model_shading.hpp): their areas and
    # rows, the polygons refused, the cuts two bands and two faces share,
    # and every pixel covered once under a graphics card's edge rule.
    add_executable(oa-app-model-shading-test src/totala/app/renderer_model_shading_test.cpp)
    target_link_libraries(oa-app-model-shading-test PRIVATE oa-present-card-scene-includes
      oa-test-support oa-options)
    add_test(NAME app-model-shading COMMAND oa-app-model-shading-test)
    set_tests_properties(app-model-shading PROPERTIES TIMEOUT 30)
  endif()
  # The card's piece transforms: a compute pass that places model vertices
  # on the graphics card as the model runtime does; and Full 3D's
  # self-check, which holds a small scene the card places to the processor.
  add_library(oa-app-card-transform src/totala/app/card_transform_gpu.cpp src/totala/app/full_3d_check.cpp)
  add_library(oa::app::card_transform ALIAS oa-app-card-transform)
  target_include_directories(oa-app-card-transform PUBLIC src/totala/app)
  target_link_libraries(oa-app-card-transform PUBLIC SDL3::SDL3 oa-formats-objects3d
    PRIVATE oa-present-gpu-world oa-sim-model-runtime oa-options)
  if(BUILD_TESTING)
    # Every vertex the card places against rebuild_transforms, for synthetic
    # piece chains; Full 3D's self-check, passing and forced to fail; with
    # game data, for every 3DO model of the installed game, and the card's
    # and the processor's time over a battle's vertices. A machine with no
    # graphics device skips both.
    add_executable(oa-app-card-transform-gpu-test src/totala/app/card_transform_gpu_test.cpp)
    target_link_libraries(oa-app-card-transform-gpu-test PRIVATE oa-app-card-transform
      oa-present-gpu-world oa-sim-model-runtime oa-formats-hpi oa-test-game-data oa-test-support
      oa-options)
    add_test(NAME app-card-transform-gpu COMMAND oa-app-card-transform-gpu-test)
    oa_add_game_data_test(app-card-transform-gpu-data oa-app-card-transform-gpu-test --data)
    set_tests_properties(app-card-transform-gpu app-card-transform-gpu-data PROPERTIES
      SKIP_RETURN_CODE 77 TIMEOUT 120)
  endif()
endif()
if(OA_BUILD_PLATFORM AND OA_SELF_CHECKS)
  add_library(oa-app-renderer-proof src/totala/app/renderer_proof.cpp
    src/totala/app/renderer_proof_backend.cpp src/totala/app/renderer_proof_gpu.cpp)
  add_library(oa::app::renderer_proof ALIAS oa-app-renderer-proof)
  target_include_directories(oa-app-renderer-proof PUBLIC src/totala/app)
  # The proof's scene is built in the live renderer's library.
  target_link_libraries(oa-app-renderer-proof PUBLIC SDL3::SDL3 oa-present-live-camera PRIVATE
    oa-app-renderer-live oa-app-renderer-projection oa-formats-png oa-formats-hpi oa-formats-tnt oa-formats-gaf
    oa-formats-objects3d oa-present-world-renderer oa-sim-model-runtime oa-options)
  if(BUILD_TESTING)
    add_executable(oa-app-renderer-proof-backend-test src/totala/app/renderer_proof_backend_test.cpp)
    target_link_libraries(oa-app-renderer-proof-backend-test PRIVATE oa-app-renderer-proof oa-test-support oa-options)
    add_test(NAME app-renderer-proof-depth COMMAND oa-app-renderer-proof-backend-test)
    add_test(NAME app-renderer-proof-gpu COMMAND oa-app-renderer-proof-backend-test --gpu)
    set_tests_properties(app-renderer-proof-gpu PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
  endif()
endif()
# The Full tier's terrain stage lives in the shared card backend
# (src/present/card-scene, oa/present/card_scene/full_terrain.hpp). The
# level rule and the tiles' quads are checked here without a renderer.
if(BUILD_TESTING)
  # The level rule at every kind of zoom; the tiles' quads over a small map
  # on three pages: places, texels, batches, the range within the map and
  # the frame well formed.
  add_executable(oa-app-full-terrain-test src/totala/app/full_terrain_test.cpp)
  target_link_libraries(oa-app-full-terrain-test PRIVATE oa-present-card-scene oa-test-support
    oa-options)
  add_test(NAME app-full-terrain COMMAND oa-app-full-terrain-test)
  set_tests_properties(app-full-terrain PROPERTIES TIMEOUT 60)
endif()
# The Full tier's stages live in the shared card backend
# (src/present/card-scene); runtime_full.cpp draws by them here.
# What the settings dialog says of the renderer, what the platform provides
# beyond SDL, video capture and the renderer host live in the app shell.
if(OA_BUILD_PLATFORM)
  # The water the default view draws over the Full tier's terrain
  # (renderer_water_classic.hpp).
  add_library(oa-app-water-classic src/totala/app/renderer_water_classic.cpp)
  add_library(oa::app::water_classic ALIAS oa-app-water-classic)
  target_include_directories(oa-app-water-classic PUBLIC src/totala/app)
  target_link_libraries(oa-app-water-classic PUBLIC oa-present-card-scene oa-formats-tnt oa-app-renderer-water PRIVATE oa-options)
  if(BUILD_TESTING)
    add_executable(oa-app-water-classic-test src/totala/app/renderer_water_classic_test.cpp)
    target_link_libraries(oa-app-water-classic-test PRIVATE oa-app-water-classic oa-test-support oa-options)
    add_test(NAME app-water-classic COMMAND oa-app-water-classic-test)
    set_tests_properties(app-water-classic PROPERTIES TIMEOUT 60)
  endif()
  if(BUILD_TESTING)
    # The Full tier's stages held to TA's own pictures: they compare with the
    # bands, so they stay with the game; what needs no game is tested in
    # src/present/card-scene.
    add_executable(oa-app-full-effects-test src/totala/app/full_effects_test.cpp)
    target_link_libraries(oa-app-full-effects-test PRIVATE oa-present-card-scene
      oa-app-renderer-effects oa-test-support oa-options)
    add_test(NAME app-full-effects COMMAND oa-app-full-effects-test)
    # The model stage on SDL's software renderer over a transparent target,
    # read back against the processor's raster of the same list drawn
    # through the bridge: synthetic scenes of flat and textured models at
    # rest and turned, a depth-sorted unit, units whose polygons cross or
    # lie each over the next, drawn with holes, a lit building and its bright
    # page, a cloaked unit, a unit under construction, units under water
    # of both sides, polygons of the image key clearing what lies under
    # them, each one's region found once and a piece apart from it kept
    # whole, carried units, shadows into the target and straight
    # into the frame, the game's own shadows each drawn with its model (New
    # unit shadows off), shadows lighter at zoom 0.5 and none at a quarter on
    # both sides, a projectile, a debris piece and a fragment, a
    # back-facing polygon left out, the pages placed once and uploaded, and
    # a frame at zoom 2; with --data, every unit model of the installed
    # game at zoom 1, drawn from a cached image with and without a depth
    # plane, held to the bounds the figures print, and every model with a
    # depth plane, a colour a face, its faces held to the processor's.
    add_executable(oa-app-full-models-test src/totala/app/runtime_full_models_test.cpp
      src/totala/app/world_bands.cpp src/totala/app/world_draws.cpp)
    target_include_directories(oa-app-full-models-test PRIVATE src/totala/app)
    target_link_libraries(oa-app-full-models-test PRIVATE oa-present-card-scene
      oa-present-effects-shared oa-formats-hpi
      oa-formats-tdf oa-present-shader-packs oa-platform-job-pool SDL3::SDL3 oa-test-game-data oa-test-support
      oa-options)
    add_test(NAME app-full-models COMMAND oa-app-full-models-test)
    set_tests_properties(app-full-models PROPERTIES TIMEOUT 180
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    add_test(NAME app-full-models-data COMMAND oa-app-full-models-test --data)
    set_tests_properties(app-full-models-data PROPERTIES TIMEOUT 900
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    oa_game_data_tests(app-full-models-data)
    # The Full tier's sprite stage (runtime_full.hpp) on SDL's software
    # renderer over a surface: a synthetic scene of sprites, blended
    # sprites, particle squares, lines and selection lines in one list,
    # drawn by the card from the sprite pages and by the bands on the
    # processor; the card's picture equals the processor's exactly where
    # sprites are opaque, at zooms 1 and 2, and within 2 levels where the
    # alpha table blends them, with the lines held to the game's lines and
    # the squares exact; the stage's order, batches, fog states (a sprite
    # under a cell out of sight greyed, under a never-mapped cell left out),
    # a feature's frame cut off where the map the view shows ends, the
    # refusals, the pages overflowing a frame, a pinned digest of the
    # frame, and a feature's shadow frames, drawn and blended, as dark as
    # the list's shadow level on both sides and left out at level 0. With
    # --data, a scene of the installed game's GAF frames
    # through its palette and alpha table.
    add_executable(oa-app-full-sprites-test src/totala/app/full_sprites_test.cpp
      src/totala/app/world_bands.cpp src/totala/app/world_draws.cpp)
    target_include_directories(oa-app-full-sprites-test PRIVATE src/totala/app)
    target_link_libraries(oa-app-full-sprites-test PRIVATE oa-present-card-scene
      oa-present-effects-shared oa-app-card-executor
      oa-present-gpu-world oa-present oa-present-model oa-present-world-renderer
      oa-formats-gaf oa-formats-hpi oa-sim-effect-particles oa-sim-model-runtime
      oa-present-shader-packs oa-platform-job-pool SDL3::SDL3 oa-test-game-data oa-test-support
      oa-options)
    add_test(NAME app-full-sprites COMMAND oa-app-full-sprites-test)
    set_tests_properties(app-full-sprites PROPERTIES TIMEOUT 120
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    add_test(NAME app-full-sprites-data COMMAND oa-app-full-sprites-test --data)
    set_tests_properties(app-full-sprites-data PROPERTIES TIMEOUT 300
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    oa_game_data_tests(app-full-sprites-data)
    # The check host's table (check_host.hpp) and the parts of it that need
    # no running game: the pointer events it makes, the gadgets it finds and
    # the text it hands back.
    add_executable(oa-app-check-host-test src/totala/app/check_host_test.cpp src/totala/app/check_host_input.cpp)
    target_link_libraries(oa-app-check-host-test PRIVATE oa-app-headers oa-ui-gui-layout
      oa-ui-screen-registry SDL3::SDL3 oa-options)
    add_test(NAME app-check-host COMMAND oa-app-check-host-test)
    # The render corpus: seven scenes of the default view at 640x480 and
    # 1280x1024, zoom 1, drawn by the game in Software and in Full 3D, held to
    # the digests and ceilings pinned in digests.tsv and to the limits of
    # render_corpus_rules.hpp. It leaves the video driver to the
    # environment, so that it draws on a graphics card where there is one and
    # on SDL's software renderer on the dummy driver. Skips under 2 GiB. Its
    # rules are checked apart (app-render-corpus-rules, src/totala/app/CMakeLists.txt).
    if(OA_SELF_CHECKS AND IS_DIRECTORY "${OA_GAME_DIR}")
      set(oa_render_corpus_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/render-corpus")
      file(MAKE_DIRECTORY "${oa_render_corpus_dir}")
      file(WRITE "${oa_render_corpus_dir}/render-corpus.conf" "open-annihilation-preferences 1\n")
      add_test(NAME native-render-corpus COMMAND oa-game --game-dir "${OA_GAME_DIR}" --skip-intro --mute
        --check-render-corpus "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/tests/render-corpus/digests.tsv"
        --hardware-acceleration=full --force-capable
        --preferences-file "${oa_render_corpus_dir}/render-corpus.conf")
      set_tests_properties(native-render-corpus PROPERTIES TIMEOUT 600 LABELS ta
        WORKING_DIRECTORY "${oa_render_corpus_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
    endif()
  endif()
endif()
# The files a director render writes (--render-script), the ffmpeg runs that
# encode them, the director bundle (.oamovie) that carries a script with
# its recording (director_output.hpp, docs/director.md), and the frame times
# --frame-times writes (director_frame_times.hpp).
if(OA_BUILD_PLATFORM)
  add_library(oa-app-director-output src/totala/app/director_output.cpp src/totala/app/director_frame_times.cpp)
  add_library(oa::app::director_output ALIAS oa-app-director-output)
  target_link_libraries(oa-app-director-output PUBLIC oa-app-headers oa-formats-zip oa-formats-oascript
    oa-base-sha256 SDL3::SDL3 PRIVATE oa-platform-shims oa-audio-offline-mix oa-base-threads
    oa-app-shell-capture oa-formats-png oa-options)
  if(BUILD_TESTING)
    # File names, encoder arguments, the files of a render with encoding
    # off, stills, the environment's settings and bundles, malformed ones
    # included.
    add_executable(oa-app-director-output-test src/totala/app/director_output_test.cpp)
    target_link_libraries(oa-app-director-output-test PRIVATE oa-app-director-output
      oa-audio-offline-mix oa-formats-png oa-formats-zip oa-base-sha256 oa-options)
    add_test(NAME app-director-output COMMAND oa-app-director-output-test)
    # A render encoded by the installed ffmpeg and played back; skipped where
    # there is none, and in a build that starts no other programs.
    if(OA_PROCESS_SPAWNING)
      add_test(NAME app-director-output-encoder COMMAND oa-app-director-output-test --encoder)
      set_tests_properties(app-director-output-encoder PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()
    # The frame times' lines, columns and summary, the frames a second they
    # imply on one thread, and the file they are written to.
    add_executable(oa-app-director-frame-times-test src/totala/app/director_frame_times_test.cpp)
    target_link_libraries(oa-app-director-frame-times-test PRIVATE oa-app-director-output
      oa-test-support oa-options)
    add_test(NAME app-director-frame-times COMMAND oa-app-director-frame-times-test)
  endif()
endif()
# The index pass (--replay-index, docs/replays.md): the notes a recording's
# own stream holds, and the index built from them and the replayed timeline.
add_library(oa-app-replay-index src/totala/app/replay_index.cpp)
add_library(oa::app::replay_index ALIAS oa-app-replay-index)
target_link_libraries(oa-app-replay-index PUBLIC oa-app-headers oa-formats-oademo oa-media-director
  PRIVATE oa-formats-tad oa-data-replays oa-session-demo oa-netgame oa-present oa-core-types
    oa-options)
if(BUILD_TESTING)
  # Notes read from a made-up recording of every kind of record, also from
  # files past the 512 MiB a whole read takes, the index built from a made-up
  # timeline, and the refusals.
  add_executable(oa-app-replay-index-test src/totala/app/replay_index_test.cpp)
  target_link_libraries(oa-app-replay-index-test PRIVATE oa-app-replay-index oa-formats-oademo
    oa-formats-tad oa-media-director oa-netgame oa-session-demo oa-core-types oa-base-sha256
    oa-base-zstd oa-test-support oa-options)
  add_test(NAME app-replay-index COMMAND oa-app-replay-index-test)
  set_tests_properties(app-replay-index PROPERTIES TIMEOUT 600)
endif()
# Installed map packs: each pack's maps from its manifest, cached by the
# pack's SHA-256, and whether one map fits the base game.
add_library(oa-app-map-packs src/totala/app/map_packs.cpp)
add_library(oa::app::map_packs ALIAS oa-app-map-packs)
target_include_directories(oa-app-map-packs PUBLIC src/totala/app)
target_compile_features(oa-app-map-packs PUBLIC cxx_std_20)
target_link_libraries(oa-app-map-packs PUBLIC oa-app-content-maps oa-app-game-directory oa-app-package-install
  oa-data-map-pack oa-data-map-fit oa-formats-hpi oa-formats-ota oa-app-shell-user-folder oa-base-sha256)
if(BUILD_TESTING)
  add_executable(oa-game-options-test src/totala/app/startup_test.cpp)
  target_link_libraries(oa-game-options-test PRIVATE oa-app-game-options oa-data-enhanced-mode oa-options)
  add_test(NAME game-options COMMAND oa-game-options-test)
  # Mod folders' summaries over scratch folders: a profile's name, version and
  # description, a folder without a profile or with a damaged one, and
  # badges of each colour type, scaled down, damaged or too large.
  add_executable(oa-app-mod-summary-test src/totala/app/mod_summary_test.cpp)
  target_link_libraries(oa-app-mod-summary-test PRIVATE oa-app-game-directory oa-app-mod-profile
    oa-formats-png oa-test-support oa-options)
  add_test(NAME app-mod-summary COMMAND oa-app-mod-summary-test)
  # A copy of a 0.7 home folder, written as that release wrote it. The
  # engine's own lookups find the preferences, the saved games and the
  # imported files, and the copy is left unchanged. The source sits in
  # src/totala/app, with the lookups it calls.
  add_executable(oa-app-installed-release-test
    src/totala/app/installed_release_test.cpp)
  target_link_libraries(oa-app-installed-release-test PRIVATE oa-app-game-files
    oa-app-shell-user-folder oa-platform-game-installs oa-platform-shims oa-test-support oa-options)
  add_test(NAME app-installed-release COMMAND oa-app-installed-release-test)
  # Two packs' maps, a refresh that rereads one manifest, a broken manifest,
  # and, with the game's data, a map that fits the base game and one that does not.
  add_executable(oa-app-map-packs-test src/totala/app/map_packs_test.cpp)
  target_link_libraries(oa-app-map-packs-test PRIVATE oa-app-map-packs oa-formats-hpi
    oa-formats-tnt oa-test-support oa-test-game-data oa-options)
  add_test(NAME app-map-packs COMMAND oa-app-map-packs-test)
  set_tests_properties(app-map-packs PROPERTIES TIMEOUT 30)
  oa_add_game_data_test(app-map-packs-data oa-app-map-packs-test --data)
  set_tests_properties(app-map-packs-data PROPERTIES TIMEOUT 120)
  add_executable(oa-game-directory-test src/totala/app/game_directory_test.cpp)
  target_link_libraries(oa-game-directory-test PRIVATE oa-app-game-directory oa-app-headers oa-formats-hpi
    oa-platform-preferences oa-platform-shims oa-test-game-data oa-options)
  add_test(NAME game-directory COMMAND oa-game-directory-test)
  # Each console action's key code, and an id the console does not run.
  add_executable(oa-app-console-actions-test src/totala/app/console_actions_test.cpp
    src/totala/app/console_actions.cpp)
  target_link_libraries(oa-app-console-actions-test PRIVATE oa-ui-console oa-test-support oa-options)
  add_test(NAME app-console-actions COMMAND oa-app-console-actions-test)
  # The composed mount of the chosen bundles, in the game's own order, matches
  # a scan of one folder that holds the same files. Battle Tactics off keeps
  # totala4.hpi inside the first ten plain archives. Music and movies are
  # found in the bundle folders without regard to case.
  add_executable(oa-app-content-mount-test src/totala/app/content_mount_test.cpp)
  target_link_libraries(oa-app-content-mount-test PRIVATE oa-app-game-directory oa-app-game-files
    oa-formats-hpi oa-formats-tdf oa-base-sha256 oa-audio oa-test-support oa-options)
  target_compile_definitions(oa-app-content-mount-test PRIVATE
    OA_STOCK_FILES_FIXTURE="${CMAKE_SOURCE_DIR}/tests/data/stock-files")
  add_test(NAME app-content-mount COMMAND oa-app-content-mount-test)
  # A profile names installation archives: a file resolves from the mod's
  # archive, then the named archive, then the base archive, the same for a
  # mod folder and a copied install. A missing named archive makes the
  # folder unusable.
  add_executable(oa-app-installation-archives-test src/totala/app/installation_archives_test.cpp)
  target_link_libraries(oa-app-installation-archives-test PRIVATE oa-app-game-directory
    oa-formats-hpi oa-test-support oa-options)
  add_test(NAME app-installation-archives COMMAND oa-app-installation-archives-test)
  # The installation OA_GAME_DIR names passes the folder dialog's check.
  oa_add_game_data_test(game-directory-install oa-game-directory-test --install)
  # The demo's installer recognised and its archive unpacked, over a
  # synthetic installer; with --data, over the one OA_DEMO_INSTALLER names.
  add_executable(oa-demo-installer-test src/totala/app/demo_installer_test.cpp)
  target_link_libraries(oa-demo-installer-test PRIVATE oa-app-game-files oa-app-game-directory oa-app-headers oa-base-sha256
    oa-formats-hpi oa-formats-pe-test-image oa-test-game-data oa-options)
  add_test(NAME demo-installer COMMAND oa-demo-installer-test)
  add_test(NAME demo-installer-data COMMAND oa-demo-installer-test --data)
  set_tests_properties(demo-installer-data PROPERTIES TIMEOUT 300)
  oa_demo_installer_tests(demo-installer-data)
  # The import core over synthetic folders: the leave-out table, the name
  # check, the plan and its space, the copy, stopping and resuming, the
  # commit, recovery, adopting and the additions and removals; with --data,
  # a subset of OA_GAME_DIR and the demo route over OA_DEMO_INSTALLER.
  add_executable(oa-app-game-files-import-test src/totala/app/game_files_import_test.cpp)
  target_link_libraries(oa-app-game-files-import-test PRIVATE oa-app-game-files oa-test-support
    oa-test-game-data oa-options)
  add_test(NAME app-game-files-import COMMAND oa-app-game-files-import-test)
  oa_add_game_data_test(app-game-files-import-data oa-app-game-files-import-test --data)
  set_tests_properties(app-game-files-import-data PROPERTIES TIMEOUT 300)
  oa_demo_installer_tests(app-game-files-import-data)
  # The managed copy of a fixture install: an interrupted copy resumed, the
  # source left unchanged, and the content-copy check. A base game left
  # incomplete is not taken as copied.
  add_executable(oa-app-content-copy-test src/totala/app/content_copy_test.cpp)
  target_link_libraries(oa-app-content-copy-test PRIVATE oa-app-game-files oa-platform-shims
    oa-test-support oa-options)
  add_test(NAME app-content-copy COMMAND oa-app-content-copy-test)
  set_tests_properties(app-content-copy PROPERTIES TIMEOUT 60)
  # The disk image for older Macs: a fixture image opens without being the
  # known installer, the game folder is chosen over a decoy, and a file streams.
  add_executable(oa-app-disk-image-test src/totala/app/disk_image_test.cpp)
  target_link_libraries(oa-app-disk-image-test PRIVATE oa-app-game-files oa-platform-shims
    oa-test-support oa-base-sha256 oa-options)
  target_compile_definitions(oa-app-disk-image-test PRIVATE
    OA_UDIF_FIXTURE="${CMAKE_SOURCE_DIR}/src/formats/udif/tests/data/fixture.dmg")
  add_test(NAME app-disk-image COMMAND oa-app-disk-image-test)
  # The macOS installer reader: a small package copied in one pass, and the
  # check that reports its files.
  add_executable(oa-app-macos-installer-test src/totala/app/macos_installer_test.cpp)
  target_link_libraries(oa-app-macos-installer-test PRIVATE oa-app-game-files oa-platform-shims
    ZLIB::ZLIB oa-test-support oa-options)
  add_test(NAME app-macos-installer COMMAND oa-app-macos-installer-test)
  set_tests_properties(app-macos-installer PROPERTIES TIMEOUT 60)
  # The last mutator set of each setup and the crash record: a set read back
  # as the canonical loadout, text that is no set, and the sentinel file in
  # scratch folders.
  add_executable(oa-app-mutators-memory-test src/totala/app/mutators_memory_test.cpp)
  target_link_libraries(oa-app-mutators-memory-test PRIVATE oa-app-mutators-memory
    oa-test-support oa-options)
  add_test(NAME app-mutators-memory COMMAND oa-app-mutators-memory-test)
  set_tests_properties(app-mutators-memory PROPERTIES TIMEOUT 30)
  # An installed brain's files, the refusals, and the seat a choice resolves to.
  add_executable(oa-app-brain-seats-test src/totala/app/brain_seats_test.cpp)
  target_link_libraries(oa-app-brain-seats-test PRIVATE oa-app-brain-seats oa-test-support
    oa-base-sha256 oa-formats-zip oa-options)
  add_test(NAME app-brain-seats COMMAND oa-app-brain-seats-test
    "${PROJECT_SOURCE_DIR}/brains/classic")
  set_tests_properties(app-brain-seats PROPERTIES TIMEOUT 60)
  # The ticks that take a world shot, the scale of a small, a large and an
  # over-large map, the reduction of map pixels, the names and index lines.
  add_executable(oa-app-world-shots-test src/totala/app/world_shots_test.cpp)
  target_link_libraries(oa-app-world-shots-test PRIVATE oa-app-world-shots oa-test-support
    oa-options)
  add_test(NAME app-world-shots COMMAND oa-app-world-shots-test)
  set_tests_properties(app-world-shots PROPERTIES TIMEOUT 30)
  # A Brain Lab setup's seats and file, the setup's window and its map's
  # start positions, the tick its match ends on, the report's lines, a
  # windowed match's streams, its panels' layout and the unit inspector's rows.
  add_executable(oa-app-brain-lab-test src/totala/app/brain_lab_test.cpp
    src/totala/app/tests/brain_record_result_test.cpp)
  target_link_libraries(oa-app-brain-lab-test PRIVATE oa-app-brain-lab oa-sim-match-runtime
    oa-test-support oa-options)
  add_test(NAME app-brain-lab COMMAND oa-app-brain-lab-test)
  set_tests_properties(app-brain-lab PROPERTIES TIMEOUT 30)
  # A turn's record lines are written after the turn, in the same bytes, and
  # a turn that would pass 1 GiB ends the file instead of growing without a bound.
  add_executable(oa-app-brain-record-turn-test src/totala/app/tests/brain_record_turn_test.cpp)
  target_link_libraries(oa-app-brain-record-turn-test PRIVATE oa-app-headers oa-test-support
    oa-options)
  add_test(NAME app-brain-record-turn COMMAND oa-app-brain-record-turn-test)
  set_tests_properties(app-brain-record-turn PROPERTIES TIMEOUT 30)

  # The check match: the game's unit types, the commander at the centre, and
  # what the brain reads. It needs the installed game.
  add_executable(oa-app-brain-check-test src/totala/app/brain_check_test.cpp)
  target_link_libraries(oa-app-brain-check-test PRIVATE oa-app-brain-check oa-app-brain-seats
    oa-formats-hpi oa-data-defs oa-test-game-data oa-test-support oa-options)
  oa_add_game_data_test(app-brain-check-data oa-app-brain-check-test --data)
  set_tests_properties(app-brain-check-data PROPERTIES TIMEOUT 120)
  # Chat a computer seat reads and sends: what it may say, who hears it, and
  # the pace of one line per 30 ticks.
  add_executable(oa-app-seat-chat-test src/totala/app/seat_chat_test.cpp)
  target_link_libraries(oa-app-seat-chat-test PRIVATE oa-app-seat-chat oa-options)
  add_test(NAME app-seat-chat COMMAND oa-app-seat-chat-test)
  set_tests_properties(app-seat-chat PROPERTIES TIMEOUT 30)
  # The draw states the match renderer keeps per unit slot and per 3D feature.
  add_executable(oa-match-model-draws-test src/totala/app/match_model_draws_test.cpp)
  target_link_libraries(oa-match-model-draws-test PRIVATE oa-app-headers oa-present-model oa-sim-feature-runtime
    oa-options)
  add_test(NAME match-model-draws COMMAND oa-match-model-draws-test)
  # A wreck's picture follows its record down through deep water until it
  # rests, and a wreck on land stays where it was placed.
  add_executable(oa-match-wreck-draw-test src/totala/app/runtime_match_render_test.cpp)
  target_link_libraries(oa-match-wreck-draw-test PRIVATE oa-app-headers oa-present-model
    oa-sim-feature-runtime oa-options)
  add_test(NAME match-wreck-draw COMMAND oa-match-wreck-draw-test)
  # What frames between two ticks show: the blends of places, angles and
  # piece poses, the poses each tick leaves, and projectiles and debris
  # followed from one tick to the next.
  add_executable(oa-app-presentation-interpolation-test src/totala/app/presentation_interpolation_test.cpp
    src/totala/app/presentation_interpolation.cpp)
  target_link_libraries(oa-app-presentation-interpolation-test PRIVATE oa-app-headers
    oa-present-model oa-sim-effect-particles oa-options)
  add_test(NAME app-presentation-interpolation COMMAND oa-app-presentation-interpolation-test)
  # Independent unit histories captured on the drawing pool retain every
  # field and script rate of the calling-thread capture.
  add_executable(oa-app-presentation-capture-test src/totala/app/presentation_capture_test.cpp
    src/totala/app/presentation_capture.cpp src/totala/app/presentation_interpolation.cpp)
  target_link_libraries(oa-app-presentation-capture-test PRIVATE oa-app-headers
    oa-present-model oa-sim-match-runtime oa-platform-job-pool oa-base-float-precision oa-options)
  add_test(NAME app-presentation-capture COMMAND oa-app-presentation-capture-test)
  # Drawing choices from Enhanced Mode, Graphics and the frame, with no revision.
  add_executable(oa-app-presentation-policy-test src/totala/app/presentation_policy_test.cpp)
  target_link_libraries(oa-app-presentation-policy-test PRIVATE oa-app-headers oa-options)
  add_test(NAME app-presentation-policy COMMAND oa-app-presentation-policy-test)
  # Exact shared model-space transforms, owner-local poses and bounded
  # fallback while planning animated unit draws.
  add_executable(oa-app-model-transform-cache-test src/totala/app/model_transform_cache_test.cpp
    src/totala/app/presentation_interpolation.cpp)
  target_link_libraries(oa-app-model-transform-cache-test PRIVATE oa-app-headers
    oa-present-model oa-sim-model-runtime oa-sim-effect-particles oa-test-support oa-options)
  add_test(NAME app-model-transform-cache COMMAND oa-app-model-transform-cache-test)
  # Owned bounded root prefixes retain canonical inputs while their final
  # rendering turn uses signed Q30 arithmetic and point-free piece bounds.
  add_executable(oa-app-root-prefix-geometry-test src/totala/app/root_prefix_geometry_test.cpp)
  target_link_libraries(oa-app-root-prefix-geometry-test PRIVATE oa-app-headers
    oa-sim-model-runtime oa-base-game-math oa-test-support oa-options)
  add_test(NAME app-root-prefix-geometry COMMAND oa-app-root-prefix-geometry-test)
  set_tests_properties(app-root-prefix-geometry PROPERTIES TIMEOUT 30)
  # Rendering-only prefix publication keeps canonical geometry debt until a
  # rejected draw obtains current native vectors and actual image pixels.
  add_executable(oa-app-root-prefix-model-plan-test src/totala/app/root_prefix_model_plan_test.cpp src/totala/app/benchmark_thread_cpu.cpp)
  target_link_libraries(oa-app-root-prefix-model-plan-test PRIVATE oa-app-headers
    oa-present-card-scene-includes
    oa-present-model oa-present-world-renderer oa-sim-model-runtime oa-base-game-math
    oa-test-support oa-options)
  add_test(NAME app-root-prefix-model-plan COMMAND oa-app-root-prefix-model-plan-test)
  add_executable(oa-app-deferred-model-geometry-test src/totala/app/deferred_model_geometry_test.cpp)
  target_link_libraries(oa-app-deferred-model-geometry-test PRIVATE oa-app-headers
    oa-present-model oa-sim-model-runtime oa-test-support oa-options)
  add_test(NAME app-deferred-model-geometry COMMAND oa-app-deferred-model-geometry-test)
  # A build preview's bands (build_preview_bands.hpp) on a tall box: where
  # its scanline starts and ends as it climbs and as it sweeps toward each
  # facing, and where the processor's picture lights the sweep.
  add_executable(oa-app-build-preview-bands-test src/totala/app/build_preview_bands_test.cpp)
  target_link_libraries(oa-app-build-preview-bands-test PRIVATE oa-app-headers oa-app-view-rules
    oa-present-model oa-sim-model-runtime oa-test-support oa-options)
  add_test(NAME app-build-preview-bands COMMAND oa-app-build-preview-bands-test)
  find_package(Threads REQUIRED)
  add_executable(oa-app-plan-work-counts-test src/totala/app/plan_work_counts_test.cpp src/totala/app/benchmark_thread_cpu.cpp)
  target_link_libraries(oa-app-plan-work-counts-test PRIVATE oa-test-support Threads::Threads
    oa-options)
  add_test(NAME app-plan-work-counts COMMAND oa-app-plan-work-counts-test)
  # A private pre-planning geometry proof is held to independently rebuilt
  # native model vertices before any Runtime caller can consume it.
  add_executable(oa-app-preplanning-visibility-bounds-test
    src/totala/app/preplanning_visibility_bounds_test.cpp src/totala/app/presentation_interpolation.cpp)
  target_link_libraries(oa-app-preplanning-visibility-bounds-test PRIVATE oa-app-headers
    oa-present-card-scene-includes
    oa-present-model oa-present-world-renderer oa-sim-model-runtime oa-base-float-precision
    oa-present-shader-packs oa-test-support oa-options)
  add_test(NAME app-preplanning-visibility-bounds
    COMMAND oa-app-preplanning-visibility-bounds-test)
  set_tests_properties(app-preplanning-visibility-bounds PROPERTIES TIMEOUT 120)
  # Current-frame picking bounds, retained by bounded unit slot with exact
  # duplicate-range merging and frame-stamp invalidation.
  add_executable(oa-app-unit-bounds-test src/totala/app/unit_bounds_test.cpp)
  target_link_libraries(oa-app-unit-bounds-test PRIVATE oa-core-types oa-test-support oa-options)
  add_test(NAME app-unit-bounds COMMAND oa-app-unit-bounds-test)
  # When the match clock steps: menus, the outcome, the pause bit, a frame
  # behind the last step and frames across the turn of the clock's reading;
  # and what a match does while the window is away.
  add_executable(oa-app-match-clock-test src/totala/app/match_clock_test.cpp src/totala/app/match_clock.cpp)
  target_link_libraries(oa-app-match-clock-test PRIVATE oa-base-game-loop oa-ui-console oa-options)
  add_test(NAME app-match-clock COMMAND oa-app-match-clock-test)
  # How a frame draws the battlefield: without a draw scale, and at the
  # zoom, the scene is the battlefield; at another scale it covers the
  # battlefield's map pixels with a margin, in even sizes, and holds every
  # pixel the nearest resample reads over the zoom range; on a window at
  # native density the card draws it at the zoom times the density.
  add_executable(oa-app-world-scaling-test src/totala/app/world_scaling_test.cpp src/totala/app/world_scaling.cpp)
  target_link_libraries(oa-app-world-scaling-test PRIVATE oa-app-headers oa-present-world-renderer
    oa-app-shell-render-policy oa-test-support oa-options)
  add_test(NAME app-world-scaling COMMAND oa-app-world-scaling-test)
  # The view's zoom floor for each Maximum zoom out choice and the whole
  # map's fit on maps and battlefields of every shape; the far view's
  # terrain pyramid against the means of the map pixels it stands for, the
  # level each zoom reads, the filter against a sum over the texels and the
  # same on one and on several drawing threads; and the units' dots, framed
  # and clipped.
  add_executable(oa-app-far-view-test src/totala/app/far_view_test.cpp src/totala/app/far_view.cpp)
  target_link_libraries(oa-app-far-view-test PRIVATE oa-app-shell-battle-camera oa-app-headers oa-formats-tnt oa-formats-hpi
    oa-formats-objects3d oa-sim-model-runtime
    oa-platform-job-pool oa-ui-engine-settings oa-test-support oa-options)
  add_test(NAME app-far-view COMMAND oa-app-far-view-test)
  # Photo mode's zoom: the whole map through eight times on the processor
  # and the turned view, and no farther out than Full's classic view draws,
  # on maps that fit, maps between Full's floor and normal size, maps past
  # that floor and maps past the farthest zoom. The player's zoom settings
  # are not an argument.
  add_executable(oa-app-photo-camera-test src/totala/app/photo_camera_test.cpp src/totala/app/photo_camera.cpp
    src/totala/app/far_view.cpp)
  target_link_libraries(oa-app-photo-camera-test PRIVATE oa-app-shell-battle-camera oa-app-headers oa-formats-tnt oa-formats-hpi
    oa-platform-job-pool oa-ui-engine-settings oa-test-support oa-options)
  add_test(NAME app-photo-camera COMMAND oa-app-photo-camera-test)
  # The battlefield's thin lines drawn band by band: lines of the frame and
  # selection lines of the model bridge, 2 pixels thick as a reduced scene
  # draws them, cover the pixels a square pen gives across the bands' edges,
  # the same on 1 to 8 bands and drawing threads; 1 pixel thick, the line's
  # own pixels. A feature's shadow frame mixed toward the game's shadow by
  # the frame's shadow level and left out at 0, and a frame's shadows set
  # from its zoom. An explosion's flash lighting the entry under each pixel
  # through the light table's row the pixel names, flashes compounding, at
  # half the row when reduced and on 1 to 8 bands alike. A projectile's lens
  # moving the pixels its rule names, as the 8-bit lens sprite does, at
  # scales 1 to 3 and within the clip, its battlefield test, and the frame
  # point it is drawn at, raised by half an odd height rounded down where
  # other things round to the nearest pixel; an explosion record's flash
  # and sprite placed the same way, on the point the record is culled on.
  # A file over the decoded threshold drawn a frame at a time, its frames
  # rendered from its bytes through the frame cache: its budget, the frame
  # drawn longest ago going first, a frame over the budget drawn without
  # being kept, and a failed frame not read again.
  add_executable(oa-app-world-draws-test src/totala/app/world_draws_test.cpp src/totala/app/world_bands.cpp src/totala/app/world_draws.cpp)
  target_link_libraries(oa-app-world-draws-test PRIVATE oa-present oa-present-model
    oa-present-effects-shared
    oa-present-card-scene-includes
    oa-present-world-renderer oa-formats-gaf oa-sim-effect-particles oa-sim-model-runtime
    oa-present-shader-packs oa-platform-job-pool oa-test-support oa-options)
  add_test(NAME app-world-draws COMMAND oa-app-world-draws-test)
  # The sticky window edge over a made-up pointer: resting on an edge stays
  # held, a push past the threshold or a flick lets the pointer go, movement
  # along an edge does not, and coming back in near an edge stays free until
  # the pointer has moved in away from the edges.
  add_executable(oa-app-sticky-edge-test src/totala/app/sticky_edge_test.cpp src/totala/app/sticky_edge.cpp)
  target_link_libraries(oa-app-sticky-edge-test PRIVATE oa-app-headers oa-test-support oa-options)
  add_test(NAME app-sticky-edge COMMAND oa-app-sticky-edge-test)
  # The log line for a faulty piece instruction a unit script ran past:
  # the unit type, its script file, the script, the instruction and the
  # piece, and what the engine did instead.
  add_executable(oa-app-script-faults-test src/totala/app/script_faults_test.cpp src/totala/app/script_faults.cpp)
  target_link_libraries(oa-app-script-faults-test PRIVATE oa-app-headers oa-sim-match-runtime
    oa-test-support oa-options)
  add_test(NAME app-script-faults COMMAND oa-app-script-faults-test)
  # The mouse's camera gestures under the Controls section's three inversion
  # switches: each turns its own gestures round and leaves the others.
  add_executable(oa-app-camera-inversion-test src/totala/app/camera_inversion_test.cpp)
  target_link_libraries(oa-app-camera-inversion-test PRIVATE oa-app-shell-battle-camera
    oa-app-headers oa-test-support oa-options)
  add_test(NAME app-camera-inversion COMMAND oa-app-camera-inversion-test)
  # The +stats overlay's panel: its rows, columns, notes and graph laid out
  # over texts of known widths and kept in place whatever the figures, its
  # place and scale on windows of every size, the height of each frame's
  # bar and the colour of each grade.
  add_executable(oa-app-frame-stats-panel-test src/totala/app/frame_stats_panel_test.cpp
    src/totala/app/frame_stats_panel.cpp)
  target_link_libraries(oa-app-frame-stats-panel-test PRIVATE oa-app-shell-frame oa-app-headers
    oa-base-game-loop oa-ui-hud oa-ui-display-layout oa-options)
  add_test(NAME app-frame-stats-panel COMMAND oa-app-frame-stats-panel-test)
  # The tests that link SDL, when it was found.
  if(TARGET SDL3::SDL3)
    # The Single Player menu's bone placed clear of its buttons on the 640 by
    # 480 menu stays clear of them through the menu's letterbox, in windows
    # of 640x480 to 3840x2160 at 100%, 150% and 200% display scaling.
    add_executable(oa-app-single-player-bone-test src/totala/app/single_player_bone_test.cpp)
    target_include_directories(oa-app-single-player-bone-test PRIVATE src/totala/app/include)
    target_link_libraries(oa-app-single-player-bone-test PRIVATE SDL3::SDL3
      oa-app-shell-window-surface oa-ui-frontend oa-ui-gui-layout oa-options)
    add_test(NAME app-single-player-bone COMMAND oa-app-single-player-bone-test)
    set_tests_properties(app-single-player-bone PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    # A 1000 by 628 point window at one pixel per point and at two: the main
    # menu's frame is the same letterbox, scaled; the setup's game step and
    # the Settings dialog keep one layout. OA_PIXEL_DENSITY grows the dummy
    # driver's window, which has no display scale of its own.
    add_executable(oa-app-retina-layout-test src/totala/app/retina_layout_test.cpp)
    target_include_directories(oa-app-retina-layout-test PRIVATE src/totala/app/include)
    target_link_libraries(oa-app-retina-layout-test PRIVATE oa-app-shell-window-surface SDL3::SDL3
      oa-ui-first-run oa-ui-engine-settings oa-options)
    oa_copy_text_fonts(oa-app-retina-layout-test
      "$<TARGET_FILE_DIR:oa-app-retina-layout-test>")
    add_test(NAME app-retina-layout COMMAND oa-app-retina-layout-test)
    set_tests_properties(app-retina-layout PROPERTIES TIMEOUT 120
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
    # An extension reads one file from the game's files: a loose file wins
    # over the same path in an archive, an archive-only file is read, and a
    # missing path returns false.
    add_executable(oa-app-game-file-test src/totala/app/game_file_test.cpp)
    target_link_libraries(oa-app-game-file-test PRIVATE oa-formats-hpi oa-test-support oa-options)
    add_test(NAME app-read-game-file COMMAND oa-app-game-file-test)
    # An extension reads the modern text faces at a size, the text settings
    # written and read back, and the focused field's place through a stub.
    add_executable(oa-app-extension-text-test src/totala/app/extension_text_test.cpp
      src/totala/app/modern_text.cpp)
    # It also draws from several threads at once, so it links the threads.
    target_link_libraries(oa-app-extension-text-test PRIVATE oa-app-headers oa-app-shell-window-surface oa-platform-text-font
      oa-present oa-base-threads SDL3::SDL3 oa-test-support oa-options)
    oa_copy_text_fonts(oa-app-extension-text-test "$<TARGET_FILE_DIR:oa-app-extension-text-test>")
    add_test(NAME app-extension-text COMMAND oa-app-extension-text-test)
    set_tests_properties(app-extension-text PROPERTIES TIMEOUT 120)
  endif()
endif()
set(oa_game_sources src/totala/app/main.cpp src/totala/app/ta_shell.cpp
  src/totala/app/screen_size.cpp src/totala/app/graphics_card.cpp
  src/totala/app/runtime_screen_size.cpp
  src/totala/app/game_directory_dialog.cpp src/totala/app/runtime.cpp
  src/totala/app/runtime_builtin_screens.cpp
  src/totala/app/runtime_screen_input.cpp
  src/totala/app/runtime_camera.cpp
  src/totala/app/runtime_campaign.cpp
  src/totala/app/runtime_live_renderer.cpp
  src/totala/app/live_battle.cpp src/totala/app/live_picture.cpp
  src/totala/app/live_unit_shading.cpp
  src/totala/app/runtime_graphics_pack_switch_check.cpp
  src/totala/app/runtime_pack_limits_check.cpp src/totala/app/runtime_turned_frame_check.cpp
  src/totala/app/runtime_live_overlays.cpp
  src/totala/app/runtime_live_unit_overlays.cpp
  src/totala/app/runtime_effects.cpp
  src/totala/app/runtime_effect_composition.cpp
  src/totala/app/runtime_console.cpp src/totala/app/console_actions.cpp src/totala/app/runtime_console_options.cpp
  src/totala/app/runtime_console_debug.cpp
  src/totala/app/runtime_console_sound.cpp src/totala/app/runtime_console_display.cpp
  src/totala/app/runtime_console_units.cpp
  src/totala/app/runtime_console_cheats.cpp src/totala/app/runtime_poster.cpp
  src/totala/app/runtime_order_overlays.cpp
  src/totala/app/runtime_events.cpp src/totala/app/menu_reading_order.cpp src/totala/app/runtime_menu_audio.cpp
  src/totala/app/runtime_frontend_host.cpp
  src/totala/app/runtime_gaf.cpp
  src/totala/app/runtime_hotkeys.cpp src/totala/app/runtime_hud.cpp src/totala/app/runtime_loading.cpp
  src/totala/app/runtime_match_hud.cpp src/totala/app/runtime_match_menus.cpp src/totala/app/runtime_load_game.cpp
  src/totala/app/runtime_order_panel.cpp
  src/totala/app/runtime_match_render.cpp src/totala/app/runtime_messages.cpp src/totala/app/runtime_seat_chat.cpp
  src/totala/app/runtime_pointer.cpp
  src/totala/app/sticky_edge.cpp src/totala/app/script_faults.cpp
  src/totala/app/runtime_present.cpp src/totala/app/runtime_display.cpp
  src/totala/app/runtime_accelerated.cpp src/totala/app/runtime_render_tier.cpp src/totala/app/runtime_renderers.cpp
  src/totala/app/runtime_tier_watch.cpp
  src/totala/app/runtime_full.cpp src/totala/app/runtime_full_overlays.cpp
  src/totala/app/runtime_terrain_filter.cpp src/totala/app/runtime_fog.cpp
  src/totala/app/runtime_pointer_press.cpp
  src/totala/app/runtime_pointer_roles.cpp src/totala/app/ta_camera_adapter.cpp
  src/totala/app/runtime_selection.cpp src/totala/app/runtime_selection_shortcuts.cpp
  src/totala/app/runtime_view_panels.cpp src/totala/app/runtime_whiteboard.cpp src/totala/app/runtime_commander_placement.cpp
  src/totala/app/runtime_megamap.cpp
  src/totala/app/runtime_skirmish_host.cpp
  src/totala/app/runtime_skirmish_start.cpp src/totala/app/runtime_map_units.cpp src/totala/app/runtime_world_draw.cpp src/totala/app/world_bands.cpp src/totala/app/world_draws.cpp src/totala/app/runtime_benchmark.cpp src/totala/app/benchmark_thread_cpu.cpp src/totala/app/runtime_music.cpp
  src/totala/app/runtime_saveload.cpp src/totala/app/runtime_brain_saves.cpp src/totala/app/runtime_saves.cpp
  src/totala/app/runtime_recordings.cpp
  src/totala/app/runtime_recorded_mutators.cpp
  src/totala/app/runtime_sides.cpp
  src/totala/app/runtime_platform.cpp
  src/totala/app/runtime_endgame.cpp src/totala/app/runtime_radar.cpp
  src/totala/app/runtime_kill_board.cpp
  src/totala/app/control_names.cpp
  src/totala/app/runtime_check_host.cpp src/totala/app/check_host_input.cpp src/totala/app/runtime_automation_host.cpp
  src/totala/app/runtime_screen_reader.cpp
  src/totala/app/spoken_updates.cpp
  src/totala/app/spoken_rules.cpp
  src/totala/app/screen_reader_tree.cpp
  src/totala/app/runtime_match_view.cpp
  src/totala/app/runtime_play_host.cpp
  src/totala/app/runtime_notices.cpp
  src/totala/app/game_file.cpp
  src/totala/app/modern_text.cpp
  src/totala/app/runtime_user_folder.cpp
  src/totala/app/runtime_mod_warning.cpp
  src/totala/app/runtime_presence_card.cpp
  src/totala/app/runtime_mod_install.cpp src/totala/app/runtime_content.cpp src/totala/app/runtime_update.cpp
  src/totala/app/runtime_update_entry.cpp
  src/totala/app/runtime_update_offer.cpp
  src/totala/app/runtime_update_install.cpp
  src/totala/app/shell_updates.cpp
  src/totala/app/update_schedule.cpp
  src/totala/app/runtime_challenge.cpp
  src/totala/app/runtime_registries.cpp
  src/totala/app/runtime_package_kinds.cpp
  src/totala/app/runtime_mutator_library.cpp
  src/totala/app/runtime_brain_library.cpp
  src/totala/app/runtime_mutators.cpp
  src/totala/app/runtime_brains.cpp
  src/totala/app/runtime_brain_lab.cpp
  src/totala/app/runtime_brain_lab_drawing.cpp
  src/totala/app/runtime_brain_lab_editor.cpp
  src/totala/app/runtime_brain_lab_inspector.cpp
  src/totala/app/runtime_brain_lab_panels.cpp
  src/totala/app/runtime_brain_lab_pause.cpp
  src/totala/app/runtime_brain_lab_reload.cpp
  src/totala/app/runtime_brain_lab_screen.cpp
  src/totala/app/runtime_brain_match.cpp
  src/totala/app/runtime_world_shots.cpp
  src/totala/app/runtime_brain_logs.cpp
  src/totala/app/runtime_minimap_movie.cpp
  src/totala/app/runtime_brain_facts.cpp
  src/totala/app/runtime_mutators_check.cpp
  src/totala/app/runtime_mutators_hacks.cpp
  src/totala/app/runtime_mutators_maps.cpp
  src/totala/app/runtime_mutators_memory.cpp
  src/totala/app/runtime_brain_seats.cpp
  src/totala/app/runtime_default_brain.cpp
  src/totala/app/runtime_pack_maps.cpp
  src/totala/app/pack_map_source.cpp
  src/totala/app/runtime_get_map.cpp
  src/totala/app/runtime_get_mutators.cpp
  src/totala/app/runtime_host_mutators.cpp
  src/totala/app/runtime_room_mutators.cpp
  src/totala/app/mod_install_watch.cpp
  src/totala/app/runtime_mission_orders.cpp src/totala/app/runtime_showcase.cpp src/totala/app/runtime_bench.cpp
  src/totala/app/match_clock.cpp
  src/totala/app/world_scaling.cpp src/totala/app/far_view.cpp
  src/totala/app/frame_stats_panel.cpp src/totala/app/runtime_frame_stats.cpp
  src/totala/app/runtime_battle_overlay.cpp
  src/totala/app/runtime_team_panels.cpp src/totala/app/panel_records.cpp
  src/totala/app/runtime_chat_panel.cpp
  src/totala/app/runtime_scroll_bars.cpp
  src/totala/app/runtime_director_view.cpp src/totala/app/runtime_director_full.cpp src/totala/app/runtime_director.cpp
  src/totala/app/runtime_director_render.cpp
  src/totala/app/photo_camera.cpp src/totala/app/runtime_photo_mode.cpp src/totala/app/runtime_photo_panel.cpp
  src/totala/app/runtime_photo_capture.cpp src/totala/app/runtime_photo_sizes.cpp
  src/totala/app/runtime_photo_poster.cpp
  src/totala/app/runtime_photo_looks.cpp src/totala/app/photo_writer.cpp src/totala/app/photo_clipboard.cpp
  src/totala/app/runtime_stage.cpp
  src/totala/app/presentation_interpolation.cpp
  src/totala/app/presentation_capture.cpp
  src/totala/app/runtime_engine_settings.cpp
  src/totala/app/runtime_engine_settings_menu.cpp
  src/totala/app/runtime_engine_settings_match.cpp
  src/totala/app/runtime_game_surface.cpp
  src/totala/app/runtime_library.cpp src/totala/app/runtime_library_actions.cpp
  src/totala/app/runtime_library_replays.cpp
  src/totala/app/runtime_library_core_prime.cpp
  src/totala/app/runtime_library_share.cpp
  src/totala/app/replay_index_pass.cpp
  src/totala/app/runtime_replay_viewer.cpp
  src/totala/app/runtime_map_browser.cpp
  src/totala/app/runtime_key_editor.cpp
  src/totala/app/runtime_keys_overlay.cpp
  src/totala/app/runtime_mutator_picker.cpp
  src/totala/app/runtime_brain_picker.cpp
  src/totala/app/oa_button_focus.cpp
  src/totala/app/runtime_brain_seats_screen.cpp
  src/totala/app/runtime_brain_room.cpp
  src/totala/app/runtime_mutator_prompts.cpp
  src/totala/app/runtime_mutator_button.cpp
  src/totala/app/runtime_mutator_room.cpp
  src/totala/app/runtime_enhanced_room_button.cpp
  src/totala/app/runtime_enhanced_skirmish_button.cpp
  src/totala/app/runtime_engine_settings_app_menu.cpp
  src/totala/app/runtime_move_formation.cpp
  src/totala/app/runtime_view_rules.cpp src/totala/app/runtime_game_text.cpp src/totala/app/runtime_language.cpp
  src/totala/app/runtime_language_notice.cpp
  src/totala/app/runtime_first_run.cpp
  src/totala/app/long_work.cpp src/totala/app/window_handover.cpp
  src/totala/app/runtime_picture_captions.cpp
  src/totala/app/runtime_renderer.cpp
  src/totala/app/runtime_touch.cpp src/totala/app/runtime_touch_actions.cpp src/totala/app/runtime_touch_camera.cpp
  src/totala/app/runtime_input_modifiers.cpp src/totala/app/runtime_key_bindings.cpp
  src/totala/app/runtime_pointer_keys.cpp
  src/totala/app/gui_actions.cpp src/totala/app/tag_actions.cpp src/totala/app/runtime_gui_actions.cpp
  src/totala/app/runtime_touch_hud.cpp
  src/totala/app/runtime_phone_hud.cpp src/totala/app/runtime_lifecycle.cpp
  src/totala/app/runtime_game_files.cpp
  src/totala/app/runtime_pad.cpp src/totala/app/runtime_pad_actions.cpp src/totala/app/runtime_pad_pointer.cpp
  src/totala/app/runtime_pad_haptics.cpp src/totala/app/runtime_text_input.cpp
  src/totala/app/runtime_typed_line.cpp
  src/totala/app/folder_chooser_screen.cpp
  src/totala/app/runtime_found_install.cpp
  src/totala/app/simulation_hash.cpp
  src/totala/app/presence_facts.cpp)
# The macOS window's live content size. A resize a full-screen change skipped
# is still the size the player sees; other systems take the size SDL reports.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  enable_language(OBJCXX)
  list(APPEND oa_game_sources src/totala/app/window_live_size.mm)
  set_source_files_properties(src/totala/app/window_live_size.mm
    PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()
# The self-checks: the --check-* options with which the game drives itself
# through its screens and orders and reports a verdict, for the native
# checks. OA_SELF_CHECKS=OFF leaves them out, as the release packages do.
set(oa_game_self_check_sources src/totala/app/runtime_checks.cpp src/totala/app/runtime_order_check.cpp
  src/totala/app/runtime_enhanced_mode_check.cpp
  src/totala/app/runtime_live_renderer_check.cpp
  src/totala/app/runtime_pack_surfaces_check.cpp
  src/totala/app/runtime_photo_check.cpp
  src/totala/app/runtime_side_orders_check.cpp
  src/totala/app/runtime_skirmish_sides_check.cpp
  src/totala/app/runtime_mod_limits_check.cpp
  src/totala/app/runtime_render_tiers_check.cpp src/totala/app/runtime_smooth_pan_check.cpp
  src/totala/app/runtime_unit_shadows_check.cpp
  src/totala/app/runtime_reclaim_check.cpp src/totala/app/runtime_weapon_fire_check.cpp
  src/totala/app/runtime_patrol_check.cpp
  src/totala/app/runtime_reclaim_cursor_check.cpp src/totala/app/runtime_wreck_pick_check.cpp
  src/totala/app/runtime_map_feature_sight_check.cpp
  src/totala/app/runtime_underwater_features_check.cpp
  src/totala/app/runtime_click_snap_check.cpp src/totala/app/runtime_build_past_edge_check.cpp
  src/totala/app/runtime_player_mute_check.cpp
  src/totala/app/runtime_build_preview_check.cpp src/totala/app/runtime_dialog_backdrop_check.cpp
  src/totala/app/runtime_render_corpus_check.cpp src/totala/app/render_corpus_rules.cpp
  src/totala/app/runtime_check_support.cpp
  src/totala/app/runtime_share_dialog_size_check.cpp
  src/totala/app/runtime_pointer_check.cpp src/totala/app/runtime_key_table_check.cpp
  src/totala/app/runtime_key_latches_check.cpp
  src/totala/app/runtime_typed_line_check.cpp
  src/totala/app/runtime_hardware_cursor_check.cpp
  src/totala/app/runtime_hold_confirm_check.cpp
  src/totala/app/runtime_order_wheel_check.cpp
  src/totala/app/runtime_away_pause_check.cpp
  src/totala/app/runtime_key_timing_check.cpp
  src/totala/app/runtime_pointer_keys_check.cpp
  src/totala/app/runtime_dgun_check.cpp
  src/totala/app/runtime_attack_command_check.cpp src/totala/app/runtime_tracking_zoom_check.cpp
  src/totala/app/runtime_zoom_memory_check.cpp
  src/totala/app/runtime_match_panel_keys_check.cpp
  src/totala/app/runtime_match_menu_presses_check.cpp src/totala/app/runtime_turret_draw_check.cpp
  src/totala/app/runtime_megamap_check.cpp src/totala/app/runtime_radar_orders_check.cpp
  src/totala/app/runtime_single_player_offers_check.cpp
  src/totala/app/runtime_inactive_loop_check.cpp src/totala/app/runtime_factory_check.cpp
  src/totala/app/runtime_factory_departure_check.cpp
  src/totala/app/runtime_unit_speech_check.cpp src/totala/app/runtime_mutator_layer_check.cpp
  src/totala/app/runtime_mutator_verdicts_check.cpp
  src/totala/app/runtime_mutator_dry_run.cpp
  src/totala/app/runtime_recorded_mutators_check.cpp
  src/totala/app/runtime_side_data_check.cpp
  src/totala/app/runtime_gadget_art_check.cpp
  src/totala/app/runtime_picture_frames_check.cpp
  src/totala/app/runtime_build_page_check.cpp
  src/totala/app/runtime_build_page_fallback_check.cpp
  src/totala/app/runtime_language_check.cpp src/totala/app/runtime_language_switch_check.cpp
  src/totala/app/runtime_language_registry_check.cpp
  src/totala/app/runtime_language_notice_check.cpp
  src/totala/app/runtime_first_run_check.cpp
  src/totala/app/runtime_progress_check.cpp
  src/totala/app/runtime_update_check.cpp
  src/totala/app/runtime_update_offer_check.cpp
  src/totala/app/runtime_update_install_check.cpp
  src/totala/app/runtime_update_roll_back_check.cpp
  src/totala/app/runtime_text_fit_check.cpp
  src/totala/app/runtime_side_column_check.cpp src/totala/app/runtime_match_bars_check.cpp
  src/totala/app/runtime_unit_pages_check.cpp src/totala/app/runtime_frontend_controls_check.cpp
  src/totala/app/runtime_briefing_narration_check.cpp src/totala/app/runtime_build_site_check.cpp
  src/totala/app/runtime_multiplayer_check.cpp src/totala/app/runtime_notice_check.cpp
  src/totala/app/runtime_user_folder_check.cpp src/totala/app/runtime_mod_switch_check.cpp
  src/totala/app/runtime_map_packs_check.cpp
  src/totala/app/runtime_map_pack_lists_check.cpp
  src/totala/app/runtime_mod_map_settings_check.cpp
  src/totala/app/runtime_map_side_check.cpp
  src/totala/app/runtime_map_browser_check.cpp
  src/totala/app/runtime_key_editor_check.cpp
  src/totala/app/runtime_replay_viewer_check.cpp
  src/totala/app/runtime_keys_overlay_check.cpp
  src/totala/app/runtime_selection_keys_check.cpp
  src/totala/app/runtime_key_capture_check.cpp
  src/totala/app/runtime_key_share_check.cpp
  src/totala/app/runtime_key_views_check.cpp
  src/totala/app/runtime_mutator_picker_check.cpp
  src/totala/app/runtime_brain_picker_check.cpp
  src/totala/app/runtime_brain_seats_check.cpp
  src/totala/app/runtime_brain_campaign_check.cpp
  src/totala/app/runtime_mutator_prompts_check.cpp
  src/totala/app/runtime_brain_saves_check.cpp
  src/totala/app/runtime_mutator_button_check.cpp
  src/totala/app/runtime_mutator_room_check.cpp
  src/totala/app/runtime_enhanced_room_check.cpp
  src/totala/app/runtime_guest_mutators_check.cpp
  src/totala/app/runtime_enhanced_skirmish_check.cpp
  src/totala/app/runtime_brain_room_check.cpp
  src/totala/app/runtime_mod_warning_check.cpp src/totala/app/runtime_mod_install_check.cpp
  src/totala/app/runtime_language_install_check.cpp src/totala/app/runtime_challenge_check.cpp
  src/totala/app/shader_install_check.cpp
  src/totala/app/runtime_registries_check.cpp
  src/totala/app/runtime_library_test.cpp src/totala/app/runtime_library_actions_check.cpp
  src/totala/app/runtime_library_map_preview_check.cpp
  src/totala/app/runtime_library_content_check.cpp
  src/totala/app/runtime_library_replays_check.cpp
  src/totala/app/runtime_library_replay_check.cpp
  src/totala/app/runtime_replays_content_check.cpp
  src/totala/app/runtime_library_core_prime_check.cpp
  src/totala/app/runtime_team_panel_check.cpp src/totala/app/runtime_scroll_bar_check.cpp
  src/totala/app/runtime_interpolation_check.cpp src/totala/app/runtime_unit_playout_check.cpp
  src/totala/app/runtime_engine_settings_wiring_check.cpp src/totala/app/runtime_engine_settings_check.cpp
  src/totala/app/runtime_registered_kit_check.cpp src/totala/app/runtime_brain_lab_check.cpp
  src/totala/app/runtime_kit_gallery_check.cpp
  src/totala/app/oa_layer_check.cpp
  src/totala/app/runtime_engine_settings_match_check.cpp src/totala/app/runtime_engine_settings_dialog_check.cpp
  src/totala/app/runtime_renderer_ladder_check.cpp src/totala/app/runtime_visual_rules_check.cpp
  src/totala/app/runtime_touch_check.cpp src/totala/app/game_files_check.cpp src/totala/app/runtime_pad_check.cpp)
if(OA_SELF_CHECKS)
  list(APPEND oa_game_sources ${oa_game_self_check_sources})
endif()
# The run manifest of a director render, the settings dialog's header and the
# Game files screen's header name the engine's version, and the renderer
# records are written under it. An exported .oademo names it too. A photo's
# Software line names it, and the capture check compares that line.
set_property(SOURCE src/totala/app/runtime_director.cpp src/totala/app/runtime_engine_settings.cpp
  src/totala/app/main.cpp src/totala/app/game_files_screen.cpp src/totala/app/runtime_game_files.cpp
  src/totala/app/runtime_mutators.cpp src/totala/app/runtime_mutators_check.cpp
  src/totala/app/runtime_brain_facts.cpp src/totala/app/runtime_library_replays.cpp
  src/totala/app/runtime_photo_capture.cpp src/totala/app/runtime_photo_check.cpp APPEND
  PROPERTY COMPILE_DEFINITIONS "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
set(oa_game_libraries oa-formats-hpi oa-formats-json oa-app-game-options oa-app-game-directory oa-app-mod-profile
  oa-app-game-switch oa-ui-settings oa-ui-game-switch oa-ui-game-picker oa-app-automation-device-events oa-app-automation-input
  oa-data-enhanced-mode
  oa-app-battle-benchmark oa-app-benchmark-suite
  oa-app-shell-user-folder
  oa-app-shell
  oa-app-view-rules
  oa-app-shell-window-icon
  oa-app-shell-capture oa-app-shell-web-link oa-app-shell-render-host
  oa-ui-frontend-renderer oa-ui-gui-input oa-ui-frontend-state oa-audio-sdl
  oa-platform-preferences oa-app-command-line oa-formats-tnt oa-sim-unit-spawn-runtime oa-data-mission-types oa-data-limits oa-data-pe-icon oa-present-world-renderer oa-sim-combat-state oa-sim-match-runtime oa-sim-brains oa-sim-unit-effects oa-sim-map-runtime oa-base-game-loop oa-sim-gameplay-input oa-sim-sprite-animation oa-ui-screen-registry oa-options
  oa-ui-hud oa-present-model oa-present-unit-playout oa-present-photo oa-ui-frontend oa-ui-campaign oa-sim-session oa-ui-console
  oa-ui-services oa-sim-mission-units oa-sim-match-runtime-mission-units oa-sim-selection oa-sim-messages oa-sim-speed
  oa-data-campaign-assets oa-sim-profile oa-sim-state-hash oa-app-extensions
  oa-ui-engine-settings oa-platform-app-menu oa-platform-text-font oa-platform-job-pool
  oa-platform-render-probe oa-platform-graphics-preference-user oa-app-shell-render-policy oa-app-shell-picture-replacements oa-ui-decoded oa-base-bytes oa-base-float-precision oa-base-text
  oa-app-shell-acceleration oa-formats-png oa-data-languages oa-formats-oamod oa-platform-locale
  oa-platform-screen-reader
  oa-platform-display-modes oa-platform-display-modes-sdl
  oa-present-card-scene oa-app-card-executor
  oa-present-gpu-world oa-present-model-binding oa-formats-gltf
  oa-app-ta-render-profile
  oa-app-shell-input oa-ui-paint oa-ui-kit
  oa-ui-oa-layer
  oa-ui-touch-gestures oa-ui-touch-hud oa-app-game-files oa-ui-game-files oa-app-kingdoms-files
  oa-app-package-install oa-app-shell-package-session
  oa-app-map-packs
  oa-data-mutator-library
  oa-data-key-library
  oa-data-replays
  oa-data-brain-library
  oa-data-mutators
  oa-netgame-room-loadout
  oa-app-mutators-memory
  oa-app-brain-match
  oa-app-world-shots
  oa-app-brain-lab
  oa-present-minimap-movie
  oa-app-brain-seats
  oa-app-build-menus
  oa-app-seat-chat
  oa-ui-key-bindings oa-ui-key-editor oa-ui-photo-panel oa-ui-pad-controls oa-ui-folder-chooser oa-platform-game-installs oa-platform-file-types
  oa-data-content-bundles
  oa-ui-frontend-multiplayer oa-ui-library oa-ui-replay-viewer oa-ui-replay-shelf oa-app-content-replays oa-ui-map-browser oa-ui-mutator-picker
  oa-ui-brain-picker
  oa-ui-first-run
  oa-data-saves oa-app-shell-script-save)
# The table that combines the extensions' tables of oa-game
# (extension_list.hpp); the extensions themselves are registered with
# oa_add_extension (cmake/OaExtensions.cmake).
add_library(oa-app-extensions src/totala/app/extension_list.cpp)
add_library(oa::app::extensions ALIAS oa-app-extensions)
target_link_libraries(oa-app-extensions PUBLIC oa-app-headers
  PRIVATE oa-app-command-line oa-ui-console oa-ui-hud oa-sim-messages oa-options)
# The shell chooses and activates one game at a time.
add_subdirectory(src/app/game-switch)
# Language packs read from their folders. Total Annihilation links this
# reader. Kingdoms offers packs through the shared language module.
add_library(oa-app-language-packs STATIC src/totala/app/language_packs.cpp)
add_library(oa::app::language_packs ALIAS oa-app-language-packs)
target_include_directories(oa-app-language-packs PUBLIC src/totala/app)
target_link_libraries(oa-app-language-packs PUBLIC oa-data-languages oa-platform-text-font
  PRIVATE oa-formats-oamod oa-formats-tdf oa-platform-shims)
# The installed-face program and the pack reader test live with the
# application sources, so each check is part of that module. The library
# above exists first: the pack test links it.
add_subdirectory(src/totala/app)
if(BUILD_TESTING)
  # Each rule by which it combines two extensions' hooks.
  add_executable(oa-app-extension-list-test src/totala/app/extension_list_test.cpp)
  target_link_libraries(oa-app-extension-list-test PRIVATE oa-app-extensions oa-app-command-line
    oa-ui-console oa-ui-hud oa-sim-messages oa-options)
  add_test(NAME app-extension-list COMMAND oa-app-extension-list-test)
  # The guarded call of the hooks (hook_call.hpp): a hook of each handling
  # that throws, alone and in the combined table.
  add_executable(oa-app-hook-call-test src/totala/app/hook_call_test.cpp)
  target_link_libraries(oa-app-hook-call-test PRIVATE oa-app-extensions oa-app-command-line
    oa-test-support oa-options)
  add_test(NAME app-hook-call COMMAND oa-app-hook-call-test)
  # The player's skirmish rows through a campaign mission's options save.
  add_executable(oa-campaign-skirmish-slots-test src/totala/app/runtime_campaign_test.cpp)
  target_link_libraries(oa-campaign-skirmish-slots-test PRIVATE oa-ui-frontend-state)
  add_test(NAME campaign-skirmish-slots COMMAND oa-campaign-skirmish-slots-test)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaExtensions.cmake")
# Without SDL3's intro player, oa-game links the one that skips each movie
# with one logged line.
if(TARGET oa-media-intro-player)
  set(oa_game_intro_player oa-media-intro-player)
else()
  set(oa_game_intro_player oa-media-intro-player-null)
endif()
if(OA_BUILD_PLATFORM)
  # The game and the local registry check run the same startup windows.
  add_library(oa-app-startup-windows STATIC src/totala/app/game_files_screen.cpp
    src/totala/app/game_files_paint.cpp src/totala/app/game_files_dialog.cpp src/totala/app/game_locate.cpp
    src/totala/app/game_content_rows.cpp src/totala/app/copy_progress.cpp
    src/totala/app/library_demo_download.cpp src/totala/app/setup_before_game.cpp src/totala/app/window_pixels.cpp)
  add_library(oa::app::startup_windows ALIAS oa-app-startup-windows)
  target_include_directories(oa-app-startup-windows PUBLIC src/totala/app)
  target_link_libraries(oa-app-startup-windows
    PUBLIC oa-present-renderer oa-app-kingdoms-files oa-ui-first-run oa-ui-paint SDL3::SDL3
      oa-app-command-line oa-ui-frontend-state oa-sim-scenario oa-app-shell-window-surface
      oa-app-game-switch oa-ui-library oa-ui-oa-layer
    PRIVATE oa-app-content oa-app-language-packs oa-app-automation-device-events
      oa-app-shell-render-host oa-app-render-pattern oa-app-shell-window-icon oa-app-shell-input
      oa-ui-game-switch oa-present-output oa-platform-game-installs oa-platform-locale oa-data-languages
      oa-formats-png oa-options oa-app-shell-user-folder oa-app-shell-web-address
      oa-ui-engine-settings oa-ui-folder-chooser)
  # The render host calls the known pattern's picture. Its object goes into the
  # program itself: a linker that reads each archive once may pass the pattern's
  # archive before it reads the host's.
  add_executable(oa-game ${oa_game_sources} $<TARGET_OBJECTS:oa-app-render-pattern>)
  if(TARGET oa-app-installed-face-test)
    add_dependencies(oa-app-installed-face-test oa-game)
  endif()
  if(TARGET oa-app-sun-shadow-frame-test)
    add_dependencies(oa-app-sun-shadow-frame-test oa-game)
  endif()
  if(TARGET oa-app-pack-limits-test)
    add_dependencies(oa-app-pack-limits-test oa-game)
  endif()
  if(TARGET oa-app-pack-surfaces-test)
    add_dependencies(oa-app-pack-surfaces-test oa-game)
  endif()
  if(TARGET oa-app-graphics-pack-switch-test)
    add_dependencies(oa-app-graphics-pack-switch-test oa-game)
  endif()
  if(TARGET oa-app-mod-packs-test)
    add_dependencies(oa-app-mod-packs-test oa-game)
  endif()
  target_link_libraries(oa-game PRIVATE oa-app-startup-windows)
  # The window asks the output stage where a frame sits, so both games share one place.
  target_link_libraries(oa-game PRIVATE oa-present-output)
  target_link_libraries(oa-game PRIVATE oa-present-effects-shared)
  target_link_libraries(oa-game PRIVATE oa-app-renderer-live
    oa-app-card-transform oa-app-renderer-effects oa-app-water-classic
    oa-app-bench)
  if(OA_SELF_CHECKS)
    target_link_libraries(oa-game PRIVATE oa-app-renderer-proof)
  endif()
  # The engine's build, its version and the commit it was built from, which
  # the renderer records' strikes and records are written under, so that a
  # new build starts free of what an older one recorded
  # (cmake/OaEngineBuild.cmake): written on every build, and again only when
  # it changes.
  set(oa_engine_build_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/engine-build")
  add_custom_target(oa-app-engine-build
    COMMAND ${CMAKE_COMMAND} "-DVERSION=${PROJECT_VERSION}"
      "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DOUTPUT=${oa_engine_build_dir}/oa_engine_build.hpp"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/OaEngineBuild.cmake"
    BYPRODUCTS "${oa_engine_build_dir}/oa_engine_build.hpp"
    COMMENT "Naming the engine's build"
    VERBATIM)
  add_dependencies(oa-game oa-app-engine-build)
  target_include_directories(oa-game PRIVATE "${oa_engine_build_dir}")
  # The game players start is open-annihilation (open-annihilation.exe on
  # Windows); the target keeps its name, and tests reach the file through
  # $<TARGET_FILE:oa-game>. On macOS it is the application bundle
  # open-annihilation.app, and the files that travel with it go in the
  # folder its OA_GAME_FILES_DIR property names (cmake/OaGameBundle.cmake).
  set_target_properties(oa-game PROPERTIES OUTPUT_NAME open-annihilation)
  # Visual Studio cannot write the game's program database in the optimised
  # Check build (LNK1140, limit exceeded for program database, even with
  # 8 KiB pages), so that build of the game links with no debug information.
  # Debug keeps its database. The regression suite's TODO.md tracks finding
  # the limit.
  if(MSVC)
    target_link_options(oa-game PRIVATE "$<$<CONFIG:Check>:/DEBUG:NONE>")
  endif()
  include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaGameBundle.cmake")
  oa_game_bundle(oa-game)
  if(WIN32)
    # A Windows program, so a game started from Explorer opens no console
    # window; its output goes to the log folder, or to whatever captures it.
    set_target_properties(oa-game PROPERTIES WIN32_EXECUTABLE ON)
    # open-annihilation.exe's icon and version information, and its manifest,
    # which lets it open paths longer than 259 characters where Windows has
    # long paths turned on. Visual Studio's linker merges the manifest into
    # the one it writes; other toolchains take it as a resource.
    set(OA_WINDOWS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/branding/open-annihilation.ico")
    set(oa_windows_manifest "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/open-annihilation.manifest")
    if(MSVC)
      set(OA_WINDOWS_MANIFEST_RESOURCE "")
      target_sources(oa-game PRIVATE "${oa_windows_manifest}")
    else()
      # Resource 1 of type 24: the manifest Windows reads as it starts the
      # program.
      set(OA_WINDOWS_MANIFEST_RESOURCE "1 24 \"${oa_windows_manifest}\"")
    endif()
    configure_file(src/totala/app/open-annihilation.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/open-annihilation.rc" @ONLY)
    target_sources(oa-game PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/open-annihilation.rc")
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/open-annihilation.rc" APPEND PROPERTY
      OBJECT_DEPENDS "${oa_windows_manifest}")
    # The values that ask a laptop's graphics drivers for the discrete
    # graphics card (src/platform/graphics-preference): the drivers read
    # open-annihilation.exe's own export table, so its object is linked into
    # the executable itself.
    target_link_libraries(oa-game PRIVATE oa-platform-graphics-preference)
  endif()
  target_link_libraries(oa-game PRIVATE oa-ui-display-layout oa-ui-gadget-render)
  # The recorded mutators compare a loadout with the text one recording holds.
  target_link_libraries(oa-game PRIVATE oa-session-demo)
  target_link_libraries(oa-game PRIVATE oa-media-director oa-media-director-planner oa-audio-offline-mix
    oa-formats-oascript oa-formats-zip oa-app-director-output oa-app-replay-index)
  target_link_libraries(oa-game PRIVATE ${oa_game_intro_player} SDL3::SDL3 ${oa_game_libraries}
    oa-ui-frontend-dialogs)
  # accesskit.dll beside the game. The program loads it; the link does not.
  oa_copy_accesskit_dll(oa-game)
  if(OA_SELF_CHECKS)
    # --check-map-pack-lists serves its catalogue from the test fixture.
    target_link_libraries(oa-game PRIVATE oa-netgame-http-fixture)
    if(BUILD_TESTING)
      set_source_files_properties(src/totala/app/library_demo_download.cpp PROPERTIES
        COMPILE_DEFINITIONS OA_LIBRARY_DEMO_FIXTURE=1)
      target_link_libraries(oa-app-startup-windows PRIVATE oa-app-content-demo-fixture
        oa-netgame-http-fixture oa-formats-pe-test-image oa-test-support oa-base-bytes
        oa-base-threads oa-base-sha256 oa-base-signing)
      add_executable(oa-app-library-demo-test src/totala/app/library_demo_download.cpp
        src/totala/app/library_demo_download_test.cpp)
      target_link_libraries(oa-app-library-demo-test PRIVATE oa-app-content-demo-fixture
        oa-app-content oa-app-game-files
        oa-app-game-options oa-app-shell-user-folder oa-netgame-http-fixture oa-base-signing
        oa-base-sha256 oa-base-threads oa-base-bytes oa-platform-shims oa-formats-pe-test-image
        oa-formats-zip oa-test-support oa-ui-library oa-options)
      add_test(NAME app-library-demo-download COMMAND oa-app-library-demo-test)
      set_tests_properties(app-library-demo-download PROPERTIES TIMEOUT 90)
    endif()
  endif()
  if(WIN32)
    # The shell's open verb shows the player's folders (user_folder_open.cpp).
    target_link_libraries(oa-game PRIVATE shell32 ole32)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    # window_live_size.mm reads the window the player sees.
    set_target_properties(oa-game PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
    target_link_libraries(oa-game PRIVATE "-framework AppKit")
  endif()
  if(BUILD_TESTING)
    # --version prints one line and exits before the game looks for anything.
    # It needs no game data. The Windows and Linux package checks are the reviewer's.
    add_test(NAME native-version COMMAND oa-game --version)
    set_tests_properties(native-version PROPERTIES
      PASS_REGULAR_EXPRESSION
        "^Open Annihilation [0-9]+\\.[0-9]+\\.[0-9]+(-[A-Za-z0-9.]+)? \\([a-z0-9._-]+ [A-Za-z0-9_]+, ([0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]|unknown)\\)\n?$"
      TIMEOUT 60)
    # The native checks run oa-game over the installation OA_GAME_DIR names;
    # without one they are not added. A Kingdoms native check is registered
    # with oa_add_kingdoms_native_check (cmake/OaKingdomsGameData.cmake),
    # which adds it only when OA_KINGDOMS_GAME_DIR names a directory, and its
    # name starts with native-kingdoms-.
    if(IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        oa_add_kingdoms_native_check(native-kingdoms-game-files ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_kingdoms_game_files.py"
          $<TARGET_FILE:oa-game> --game kingdoms)
        set_tests_properties(native-kingdoms-game-files PROPERTIES TIMEOUT 600)
        oa_kingdoms_hosting_checks(native-kingdoms-game-files)
        oa_add_kingdoms_native_check(native-kingdoms-brain-match ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_kingdoms_brain_match.py"
          --native $<TARGET_FILE:oa-game> --game kingdoms)
        set_tests_properties(native-kingdoms-brain-match PROPERTIES TIMEOUT 600)
        # Home Levy, the Kingdoms example, measured against the built-in player.
        oa_add_kingdoms_native_check(native-kingdoms-example-brain ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_kingdoms_example_brain.py"
          --native $<TARGET_FILE:oa-game>
          --brain "${CMAKE_CURRENT_SOURCE_DIR}/brains/examples/home-levy"
          --game kingdoms)
        set_tests_properties(native-kingdoms-example-brain PROPERTIES TIMEOUT 900)
      endif()
    endif()
    if(IS_DIRECTORY "${OA_GAME_DIR}")
      file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
      # Part way into the first Arm mission every cheat typed through the
      # chat line takes effect, as in a skirmish, and +sing sings with 3.1c's
      # honk and sing; then restart from the exit menu must start the mission
      # over with the units its first start created and cheats still allowed.
      add_test(NAME native-campaign-restart COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --campaign "Arm Campaign" --mission 0
        --match-ticks 60 --restart-at 30
        --preferences-file "${CMAKE_CURRENT_BINARY_DIR}/native-checks/campaign-restart.conf")
      set_tests_properties(native-campaign-restart PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
      # The same under a mod profile that names its own texts: +sing sings
      # with its two sounds (strings.cheat.sing-sounds), never with 3.1c's,
      # and the log's new-leader and elimination lines and the leave question
      # are its strings.message texts.
      set(oa_sing_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/campaign-sing-sounds")
      file(MAKE_DIRECTORY "${oa_sing_check_dir}")
      file(WRITE "${oa_sing_check_dir}/sing-sounds.oamod.yaml"
        "oamod: 1\n"
        "id: sing-sounds\n"
        "name: Sing sounds\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n"
        "strings:\n"
        "  status: {nanolathing: Building, paralyzed: Stunned}\n"
        "  message:\n"
        "    exit-confirm: \"Abandon this made-up war?\"\n"
        "    kill-lead: \"%d kills put %s ahead\"\n"
        "    elimination: [have folded, have been made up, are out]\n"
        "  gadget: {credits: Thanks}\n"
        "  cheat: {sing-sounds: [beep, boop]}\n")
      add_test(NAME native-campaign-sing-sounds COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --campaign "Arm Campaign" --mission 0
        --match-ticks 60 --restart-at 30 --mod "${oa_sing_check_dir}/sing-sounds.oamod.yaml"
        --preferences-file "${oa_sing_check_dir}/campaign-sing-sounds.conf")
      set_tests_properties(native-campaign-sing-sounds PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_sing_check_dir}"
        FAIL_REGULAR_EXPRESSION "sounds/(honk|sing)\\.wav")
      # The start plays the movies a mod profile names (media.movies): with
      # an empty logo and 5.zrb as its intro, only 5.zrb, and never 3.1c's
      # 1.zrb or 2.zrb, before the main menu; a game without the movies
      # finds 5.zrb missing.
      set(oa_movies_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/intro-movies")
      file(MAKE_DIRECTORY "${oa_movies_check_dir}")
      file(WRITE "${oa_movies_check_dir}/intro-movies.oamod.yaml"
        "oamod: 1\n"
        "id: intro-movies\n"
        "name: Intro movies\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-05, packager: Open Annihilation}\n"
        "media:\n"
        "  movies: {logo: \"\", intro: 5.zrb}\n")
      add_test(NAME native-intro-movies COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --headless-check --frames 1 --mod "${oa_movies_check_dir}/intro-movies.oamod.yaml"
        --preferences-file "${oa_movies_check_dir}/intro-movies.conf")
      set_tests_properties(native-intro-movies PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_movies_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "intro (5\\.[Zz][Rr][Bb]: decoded 1 frame|missing: \"[^\"]*5\\.zrb\").*native check: the game offers"
        FAIL_REGULAR_EXPRESSION "[^0-9][12]\\.[Zz][Rr][Bb]")
      # The match frame presented through SDL on dummy devices must equal the
      # CPU composition headless runs use, with the overlays visible, and a
      # nano particle fills a square two pixels on a side at zoom 1 and four
      # at zoom 2; with the battlefield's scene drawn at draw scale 1 apart
      # from the world layer, two on the scene, and the zoom's square at the
      # zoom times its place on the scene in the world layer resampled from
      # it. That scene drawn apart from
      # the world layer and resampled nearest at zoom 1 gives the world layer
      # byte for byte, and at zoom 1, 0.5 and 2 leaves what the match reads
      # back from drawing as the zoom's own frame does. A won skirmish then
      # leaves its VICTORY frame on its own for the end screen, which darkens
      # that frame at the match's size.
      set(oa_layer_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-layers")
      file(MAKE_DIRECTORY "${oa_layer_check_dir}")
      # Exact particle and terrain references exclude optional battlefield effects.
      set(oa_render_reference_preferences "open-annihilation-preferences 1\n")
      foreach(effect weapon-lighting nanolathe-lighting wreck-glow heat-distortion)
        string(APPEND oa_render_reference_preferences "\"open-annihilation.${effect}\" \"0\"\n")
      endforeach()
      file(WRITE "${oa_layer_check_dir}/match-layers.conf" "${oa_render_reference_preferences}")
      add_test(NAME native-match-layers COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-layers
        --preferences-file "${oa_layer_check_dir}/match-layers.conf")
      set_tests_properties(native-match-layers PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_layer_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The accelerated presentation, switched on by --hardware-acceleration
      # once the start-up function test passed, on SDL's software renderer
      # taken as capable, and off and on again as the flags switch it: the
      # main menu and a fight's match read back at zoom 1, by the area pass
      # at 0.5, 0.6 and 0.75 and magnified at 1.37, 2 and 4 must equal the
      # processor's composition or keep within that renderer's own filters;
      # a frame must not depend on those before it, the first after the tier
      # is switched on or the window resized among them; the picture kept for
      # screenshots must be the standard tier's and ease nothing, and
      # MakePoster's poster the standard tier's file in every tier; a slow
      # scroll at zoom 2.5 and 0.5 must move the battlefield read back by at
      # most a pixel a frame, at the scroll's rate, while the camera steps
      # whole map pixels, where at 2.5 the standard tier jumps them, and the
      # pointer must pick the unit drawn under it with the view between map
      # pixels at zoom 4; a zoom ease must make no texture; prescale targets
      # are drawn once a painted frame; switched off, every frame is the
      # standard tier's. Shadows are drawn at their zoom's level: the game's
      # own at zoom 1, half as dark at 0.5 in the standard tier and on the
      # card, lighter at a third and none at a quarter and the Full floor.
      # A tank and an aircraft beside a tree draw the same frame with New
      # unit shadows On and Off in the standard and Basic tiers, and Off the
      # Full tier's shadows shade the standard tier's pixels; a metal
      # extractor and a tank stood on two metal patches planted near the
      # commander do too, and the Full tier's shadows, On and Off, shade the
      # patches' pixels the standard tier's shade, On but for a pixel along
      # their edges.
      # Health bars keep the game's 35 by 5 pixels at zoom 1 and in, and
      # shrink zoomed out to 13 by 3 at the Full floor, alike in every tier.
      # Zoomed out to the whole map, past the zoom units are drawn whole at,
      # each tier's frame is the processor's far view, which plans no model,
      # Full's presented without leaving Full. A shot of render type 2 whose
      # lens's centre lies off the battlefield draws no lens, and a laser's
      # shot after it lists the lines it lists alone. The Arm commander's
      # laser lights in its beam's colour.
      # Pictures of one moment at zoom 0.5, 1 and 2.5 in both tiers, of the
      # shadows at each of those zooms, of the tree, the tank and the
      # aircraft and of the metal patches in each tier with New unit shadows
      # On, Off and without shadows, go to local/reports. Skips under
      # 2 GiB of memory.
      set(oa_render_tiers_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/render-tiers")
      file(MAKE_DIRECTORY "${oa_render_tiers_check_dir}")
      add_test(NAME native-live-renderer COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --check-live-renderer --skip-intro --mute
        --preferences-file "${CMAKE_CURRENT_BINARY_DIR}/native-checks/live-renderer.conf")
      set_tests_properties(native-live-renderer PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        SKIP_RETURN_CODE 77 ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
      # One turned and zoomed frame as the match draws it, by the processor,
      # so that it runs without a graphics card.
      if(Python3_EXECUTABLE)
        add_test(NAME native-live-turned-frame COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_turned_frame.py"
          $<TARGET_FILE:oa-game> "${OA_GAME_DIR}")
        set_tests_properties(native-live-turned-frame PROPERTIES TIMEOUT 180)
        # The view turned all the way round over crowded maps shows the angle
        # and the zoom asked for in every frame.
        add_test(NAME native-live-full-turn COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_full_turn.py"
          $<TARGET_FILE:oa-game> "${OA_GAME_DIR}")
        set_tests_properties(native-live-full-turn PROPERTIES TIMEOUT 300 PROCESSORS 5)
        # A camera that stops over a crowded map packs its pictures afresh
        # once at the most.
        add_test(NAME native-live-camera-stops COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_full_turn.py"
          $<TARGET_FILE:oa-game> "${OA_GAME_DIR}" stops)
        set_tests_properties(native-live-camera-stops PROPERTIES TIMEOUT 300 PROCESSORS 3)
        # The view holds still at every zoom from the nearest to the whole
        # map, from above and turned, and every zoom arrives.
        add_test(NAME native-live-still-view COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_still_view.py"
          $<TARGET_FILE:oa-game> "${OA_GAME_DIR}")
        set_tests_properties(native-live-still-view PROPERTIES TIMEOUT 600 PROCESSORS 12)
        # What the player looks at stays in view when a turned view is moved
        # while its zoom still eases.
        add_test(NAME native-live-moving-view COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_moving_view.py"
          $<TARGET_FILE:oa-game> "${OA_GAME_DIR}")
        set_tests_properties(native-live-moving-view PROPERTIES TIMEOUT 300 PROCESSORS 2)
      endif()
      add_test(NAME native-renderer-proof COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --check-renderer-proof --snapshot "${CMAKE_CURRENT_BINARY_DIR}/native-checks/renderer-proof"
        --preferences-file "${CMAKE_CURRENT_BINARY_DIR}/native-checks/renderer-proof.conf")
      set_tests_properties(native-renderer-proof PROPERTIES TIMEOUT 180 SKIP_RETURN_CODE 77)
      # The panning check enables lighting independently of the raw terrain references.
      file(WRITE "${oa_render_tiers_check_dir}/render-tiers.conf" "${oa_render_reference_preferences}")
      add_test(NAME native-render-tiers COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-render-tiers --hardware-acceleration --force-capable
        --preferences-file "${oa_render_tiers_check_dir}/render-tiers.conf")
      set_tests_properties(native-render-tiers PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_render_tiers_check_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same check under a mod profile that turns the visual rules on
      # over the installed game: everything above, with the profile's
      # overlays drawn, then the whiteboard's dot and the build tools' line
      # of sites drawn where the frame draws their map points in the
      # standard and Basic tiers, at zoom 0.5, 1 and 2.5 and with the view
      # between map pixels, the pointer finding the map pixel drawn under
      # it, the build preview drawn over its site at the scene's draw scale,
      # the megamap opening only with the Mouse wheel zoom setting off and
      # closing when it is turned on, the open megamap presented as the
      # processor composes it, a chat line
      # in the system's fonts presented as composed at each zoom, and a
      # named screenshot keeping the standard tier's battlefield; then in
      # the Full tier the dot and the line of sites down to its zoom floor of
      # a sixth, a marker's label whose shadow, outline and letter edges the
      # card draws as asked, the build preview drawn by the card, the
      # megamap at the floor too, the card drawing none of the battlefield
      # under it and, once it closes, the battlefield as it was before it
      # opened, and the chat line with what of it lies beside its backdrop
      # the card's (check_visual_rule_overlays).
      set(oa_render_visual_check_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/render-tiers-visual-rules")
      file(MAKE_DIRECTORY "${oa_render_visual_check_dir}")
      file(WRITE "${oa_render_visual_check_dir}/render-tiers.conf" "${oa_render_reference_preferences}")
      file(WRITE "${oa_render_visual_check_dir}/visual-rules.oamod.yaml"
        "oamod: 1\n"
        "id: visual-rules\n"
        "name: Visual rules\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.megamap: true\n"
        "  ui.whiteboard: true\n"
        "  ui.resource-panel: true\n"
        "  ui.camera-sharing: true\n"
        "  ui.allied-unit-display: true\n"
        "  ui.build-tools: true\n"
        "  ui.click-snap: true\n"
        "  ui.build-preview: true\n"
        "  ui.text-rendering: {unicode: true, chat-backdrop: true}\n"
        "  ui.veterancy-label: true\n"
        "  ui.effects-tweaks: true\n"
        "  ui.interface-fixes: true\n"
        "  ui.display-modes: true\n")
      add_test(NAME native-render-tiers-visual-rules COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-render-tiers --hardware-acceleration --force-capable
        --mod "${oa_render_visual_check_dir}/visual-rules.oamod.yaml"
        --preferences-file "${oa_render_visual_check_dir}/render-tiers.conf")
      set_tests_properties(native-render-tiers-visual-rules PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_render_visual_check_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same again with the modern fonts on: every
      # line of game text, the clock and the resource panel among them, in
      # those fonts, so that in the Full tier what of it lies over the
      # battlefield is left to the card, held to what its quads ask beside
      # the processor's picture, under the fog and over the kill board.
      set(oa_render_modern_check_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/render-tiers-modern-fonts")
      file(MAKE_DIRECTORY "${oa_render_modern_check_dir}")
      file(WRITE "${oa_render_modern_check_dir}/render-tiers.conf"
        "${oa_render_reference_preferences}"
        "\"open-annihilation.modern-fonts\" \"1\"\n")
      add_test(NAME native-render-tiers-modern-fonts COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-render-tiers --hardware-acceleration --force-capable
        --mod "${oa_render_visual_check_dir}/visual-rules.oamod.yaml"
        --preferences-file "${oa_render_modern_check_dir}/render-tiers.conf")
      set_tests_properties(native-render-tiers-modern-fonts PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_render_modern_check_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same check with --native-density: the window opens at the
      # display's own density, which on the dummy video driver is 1, and the
      # match is laid out in window points, stretched over the display by
      # logical presentation, read back at the display's size, at zoom 1 the
      # processor's composition enlarged by nearest replication, and picking
      # the unit drawn under the pointer. On a display above density 1 the
      # same case runs by hand, without SDL_VIDEO_DRIVER. Skips under 2 GiB.
      set(oa_render_density_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/render-density")
      file(MAKE_DIRECTORY "${oa_render_density_check_dir}")
      file(WRITE "${oa_render_density_check_dir}/render-density.conf" "${oa_render_reference_preferences}")
      add_test(NAME native-render-tiers-density COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-render-tiers --hardware-acceleration --force-capable
        --native-density
        --preferences-file "${oa_render_density_check_dir}/render-density.conf")
      set_tests_properties(native-render-tiers-density PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_render_density_check_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same case with the Native pixel density setting on in the
      # preferences file in place of --native-density.
      set(oa_render_density_setting_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/render-density-setting")
      file(MAKE_DIRECTORY "${oa_render_density_setting_dir}")
      file(WRITE "${oa_render_density_setting_dir}/render-density.conf"
        "${oa_render_reference_preferences}"
        "\"open-annihilation.native-density\" \"1\"\n")
      add_test(NAME native-render-tiers-density-setting COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-render-tiers --hardware-acceleration --force-capable
        --preferences-file "${oa_render_density_setting_dir}/render-density.conf")
      set_tests_properties(native-render-tiers-density-setting PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_render_density_setting_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # LOADGAME.GUI from Single Player and, through the SDL presenter, as the
      # save and load dialogs over a paused skirmish: each centred on the
      # screen at the side column's scale over the darkened panel below on
      # windows from 640x480 to 2560x1080, its bitmap in that palette, and each previewing the
      # chosen save's radar image and side. A click on the name field and
      # CANCEL save nothing, OK and Return save, and Escape leaves the dialog.
      # The load dialog's CANCEL and Escape return to Single Player and to the
      # in-game menu. With no save only the message that says so opens, and
      # its OK and Return go back there. A press on either
      # dialog's buttons acts only once released over the button: held, or
      # released away from it, it does nothing.
      set(oa_loadsave_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/loadsave")
      file(MAKE_DIRECTORY "${oa_loadsave_check_dir}")
      add_test(NAME native-loadsave-screens COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-load-save
        --preferences-file "${oa_loadsave_check_dir}/loadsave.conf")
      set_tests_properties(native-loadsave-screens PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_loadsave_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The in-game menus of a skirmish under Tab, the arrows, their letters,
      # both mouse buttons and the wheel, and the lists of saved games under a
      # press and an arrow, a right press and a double press.
      set(oa_menu_presses_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-menu-presses")
      file(MAKE_DIRECTORY "${oa_menu_presses_dir}")
      add_test(NAME native-match-menu-presses COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-menu-presses
        --preferences-file "${oa_menu_presses_dir}/match-menu-presses.conf")
      set_tests_properties(native-match-menu-presses PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_menu_presses_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A 4K monitor's modes as SDL lists them on Windows, at two refresh
      # rates, with the television sizes, which the checks below hand the
      # game as the display's (--display-modes): the dummy video driver
      # reports none.
      set(oa_four_k_monitor "3840x2160@60,3840x2160@30,2560x1600@60,2560x1440@60,1920x1200@60,\
1920x1080@60,1680x1050@60,1600x1200@60,1600x900@60,1440x900@60,1366x768@60,1280x1024@60,\
1280x960@60,1280x800@60,1280x720@60,1024x768@60,800x600@60,720x576@50,720x480@60,640x480@60")
      # Every option of SKIRMISH.GUI, NEWGAME.GUI and the options sub-panels
      # clicked through the SDL presenter shows the setting it changed (its
      # staged caption, frame or text) before Start; the clicked options tab
      # shows pressed and HELPTEXT shows the help under the pointer. VISUALS'
      # Screen Size lists the 4K monitor's sizes from 640x480 to 3840x2160,
      # opens on the window's size, or on Custom for a window dragged to a
      # size the monitor does not offer, and on OK and not on CANCEL sets the
      # Screen size setting and snaps the window to it; RESTORE shows the
      # setting's default, Desktop, as the size it plays at, UNDO brings back
      # the size it opened on, and OK after RESTORE sets the setting to
      # Desktop, leaving the window as it is. In a match a Screen size
      # resizes the window, and in full screen the match is drawn at it and
      # letterboxed, the pointer in the bars resting on the frame's edge.
      # NEWGAME.GUI's side emblems take a click over their whole picture; a
      # side picked by its emblem, or by its name button with the pointer,
      # Space or Return, plays its sound and the Campaign list's and lights
      # its emblem, which dims to none in 16 frontend ticks. NEWGAME.GUI's
      # Campaign list selects the clicked campaign, steps with
      # Up and Down until a button takes the focus and scrolls with its arrow;
      # a double-click on one only selects it. New Campaign shows the Missions
      # list as well, and Start opens the briefing of the mission picked there.
      set(oa_frontend_controls_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/frontend-controls")
      file(MAKE_DIRECTORY "${oa_frontend_controls_dir}")
      add_test(NAME native-frontend-controls COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-frontend-controls --display-modes "${oa_four_k_monitor}"
        --snapshot "${oa_frontend_controls_dir}/frontend-controls.ppm"
        --preferences-file "${oa_frontend_controls_dir}/frontend-controls.conf")
      set_tests_properties(native-frontend-controls PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_frontend_controls_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same under a mod profile that seeds ten skirmish players: each of
      # the ten rows shows its own metal and energy, also after a saved game,
      # and each player starts with its row's.
      set(oa_frontend_ten_players_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/frontend-controls-ten-players")
      file(MAKE_DIRECTORY "${oa_frontend_ten_players_dir}")
      file(WRITE "${oa_frontend_ten_players_dir}/ten-players.oamod.yaml"
        "oamod: 1\n"
        "id: ten-players\n"
        "name: Ten players\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-05, packager: Open Annihilation}\n"
        "settings:\n"
        "  registry-seeds: {NumSkirmishPlayers: 10}\n")
      add_test(NAME native-frontend-controls-ten-players COMMAND oa-game
        --game-dir "${OA_GAME_DIR}" --skip-intro --mute --check-frontend-controls
        --mod "${oa_frontend_ten_players_dir}/ten-players.oamod.yaml"
        --snapshot "${oa_frontend_ten_players_dir}/frontend-controls.ppm"
        --preferences-file "${oa_frontend_ten_players_dir}/frontend-controls.conf")
      set_tests_properties(native-frontend-controls-ten-players PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_frontend_ten_players_dir}"
        FAIL_REGULAR_EXPRESSION "after a saved game the [0-9] rows"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The scroll bars of the options' SOUND panel, SELMAP.GUI's map list,
      # NEWGAME.GUI's mission list and the match's preferences, driven
      # through the SDL presenter: each draws
      # its knob and arrows, a press beside the knob steps it one position, a
      # drag moves it pixel for pixel, an arrow steps and repeats, and the
      # preferences' sub-panel shows whole over the battlefield in a window
      # taller than the chrome. The map list, focused as SELMAP.GUI opens,
      # steps with Down and Up, previewing each map and scrolling a row past
      # the page's edge with its knob following, and Down moves the focus on
      # from Select Map. The mission list also steps with Up and
      # starts a double-clicked mission, and a click on Any Mission's Campaign
      # list takes the focus, so Up and Down step it and refill the missions.
      set(oa_scroll_bars_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/scroll-bars")
      file(MAKE_DIRECTORY "${oa_scroll_bars_dir}")
      add_test(NAME native-scroll-bars COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-scroll-bars
        --preferences-file "${oa_scroll_bars_dir}/scroll-bars.conf")
      set_tests_properties(native-scroll-bars PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_scroll_bars_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The Open Annihilation settings through the SDL presenter: the OA
      # button on the main menu, which opens the Library, and under Resume in
      # the in-game menu, the dialog over each, its sections, controls and
      # keys, its scrolling, OK, Cancel and Restore defaults, the preferences
      # it writes, the locks
      # a game, the command line and the renderer put on it, and each setting
      # taking effect. --force-capable lifts the software renderer's lock on
      # Vertical sync, which the dialog turns On and reads back from the
      # renderer, and on Hardware acceleration, which one step sets to Basic,
      # Full and Off through the dialog, from 2 GiB, to see the accelerated
      # tier follow it at once, Full drawn as Basic with the status saying
      # so, and come back after a drop or a function test forced to fail;
      # every other step leaves it Off, so every frame compared is drawn on
      # the processor. Screen size offers Desktop and the 4K monitor's sizes,
      # opens on the window's own, and applies 1280x720 when OK is pressed,
      # in the menus and in a game, which keeps its tick and world. In a
      # game the OA layer, drawn again only where it changed through hover
      # changes, screens opening and closing over one another, a new window
      # size, Interface size and gamma, holds the layer composed whole, and
      # the pointer's queued moves reach a modal screen as one.
      set(oa_engine_settings_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/engine-settings")
      file(MAKE_DIRECTORY "${oa_engine_settings_dir}")
      add_test(NAME native-engine-settings COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-engine-settings --force-capable
        --display-modes "${oa_four_k_monitor}"
        --preferences-file "${oa_engine_settings_dir}/engine-settings.conf")
      set_tests_properties(native-engine-settings PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_engine_settings_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A settings page, a kit screen, a notice and a prompt registered from
      # inside the engine: the page under its owner's divider at 640x480,
      # 1280x720 and 1920x1080, the screen opened by name, and the notice,
      # the prompt and the saves notice one at a time.
      set(oa_registered_kit_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/registered-kit")
      file(MAKE_DIRECTORY "${oa_registered_kit_dir}")
      add_test(NAME native-registered-kit COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-registered-kit
        --preferences-file "${oa_registered_kit_dir}/registered-kit.conf")
      set_tests_properties(native-registered-kit PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_registered_kit_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The UI kit gallery from Settings › Developer on 640x480, 1280x720 and
      # 1920x1080 windows: Compact at 1x, Large at 1x and Regular at 2x over
      # the whole window, its pixels against the gallery drawn offscreen over
      # the darkened main menu, Tab through every control, and Escape back to
      # Developer. A previous run's preferences would be read as the game
      # starts, before the check empties them, so they go first.
      set(oa_kit_gallery_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/kit-gallery")
      file(MAKE_DIRECTORY "${oa_kit_gallery_dir}")
      add_test(NAME kit-gallery-clean COMMAND ${CMAKE_COMMAND} -E rm -f
        "${oa_kit_gallery_dir}/kit-gallery.conf")
      set_tests_properties(kit-gallery-clean PROPERTIES FIXTURES_SETUP kit-gallery-clean)
      add_test(NAME native-kit-gallery COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-kit-gallery
        --preferences-file "${oa_kit_gallery_dir}/kit-gallery.conf")
      set_tests_properties(native-kit-gallery PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_kit_gallery_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED kit-gallery-clean)
      # The simulation hash an extension reads: the plain baseline with no
      # mod, a mod profile's when that profile changes the simulation, the
      # same hash through a skirmish with no mutators, then that hash folded
      # with the command line mutator's digest for one skirmish, the first
      # hash again once that match ends, a different hash after a Developer
      # Mode override of a rule in the same start, and the first hash again
      # once the settings are put back.
      set(oa_simulation_hash_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/simulation-hash")
      file(MAKE_DIRECTORY "${oa_simulation_hash_dir}")
      file(WRITE "${oa_simulation_hash_dir}/changed.oamod.yaml"
        "oamod: 1\n"
        "id: changed-rules\n"
        "name: Changed rules\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-09, packager: Open Annihilation}\n"
        "hacks:\n"
        "  units.id-reuse-delay: 90\n")
      add_test(NAME native-simulation-hash COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-simulation-hash
        --mutator "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-tough"
        --preferences-file "${oa_simulation_hash_dir}/simulation-hash.conf")
      add_test(NAME native-simulation-hash-mod COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-simulation-hash
        --mod "${oa_simulation_hash_dir}/changed.oamod.yaml"
        --mutator "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-tough"
        --preferences-file "${oa_simulation_hash_dir}/simulation-hash-mod.conf")
      set_tests_properties(native-simulation-hash native-simulation-hash-mod PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_simulation_hash_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A headless skirmish started, shut down and started again in one process,
      # each match's digest equal to a fresh process.
      set(oa_game_restart_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/game-restart")
      file(MAKE_DIRECTORY "${oa_game_restart_dir}")
      add_test(NAME native-game-restart COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --check-game-restart
        --match-ticks 30 --seed 1
        --preferences-file "${oa_game_restart_dir}/game-restart.conf")
      set_tests_properties(native-game-restart PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_game_restart_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A battle in Software with a graphics pack installed and turned off:
      # the picture and, within 8 MiB, the peak memory (KiB) of the same battle
      # with nothing installed. Other builds lay memory out differently. It
      # draws on four threads, which its ceiling was measured on: each
      # drawing thread holds memory of its own.
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8
         AND NOT OA_SANITIZERS)
        add_test(NAME native-low-memory COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_low_memory.py" 135168 armcom
          $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}" --match-ticks 300 --seed 1
          --headless-check --skip-intro --mute --draw-threads 4)
        set_tests_properties(native-low-memory PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
      endif()
      # A Total Annihilation skirmish, Kingdoms, then the same skirmish, in one
      # process, each digest equal to a fresh process. Kingdoms' folder is the
      # one OA_KINGDOMS_GAME_DIR names.
      if(IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
        add_test(NAME native-games-choice COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_game_choice.py" $<TARGET_FILE:oa-game>)
        set_tests_properties(native-games-choice PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        # Demo only, Play the Demo, and Play the Demo with no demo. The
        # Kingdoms demo arrives in the environment (OA_KINGDOMS_DEMO_DIR) and
        # the 1997 installer as the other demo tests get it
        # (OA_DEMO_INSTALLER). Without either file the check exits 77.
        add_test(NAME native-games-choice-demo COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_game_choice.py"
          $<TARGET_FILE:oa-game> --demo)
        set_tests_properties(native-games-choice-demo PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        oa_demo_installer_tests(native-games-choice-demo)
        add_test(NAME native-games-default-brain COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_default_brain.py"
          $<TARGET_FILE:oa-game>)
        set_tests_properties(native-games-default-brain PROPERTIES TIMEOUT 180
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        add_test(NAME native-games-library-actions COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_library_actions.py"
          $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool>
          $<$<AND:$<PLATFORM_ID:Linux>,$<BOOL:${OA_PROCESS_SPAWNING}>>:--folders>)
        set_tests_properties(native-games-library-actions PROPERTIES TIMEOUT 600 PROCESSORS 4
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        add_test(NAME native-games-library-controls COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/library/tests/check_native_library_controls.py"
          $<TARGET_FILE:oa-game> $<TARGET_FILE:oa-tool>
          $<$<AND:$<PLATFORM_ID:Linux>,$<BOOL:${OA_PROCESS_SPAWNING}>>:--dialog>)
        set_tests_properties(native-games-library-controls PROPERTIES TIMEOUT 300
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
        set(oa_game_switch_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/game-switch")
        file(MAKE_DIRECTORY "${oa_game_switch_dir}")
        add_test(NAME native-games-switch COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_game_switch.py"
          $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --skip-intro --mute --headless-check --check-game-switch
          --match-ticks 30 --seed 1
          --preferences-file "${oa_game_switch_dir}/game-switch.conf")
        set_tests_properties(native-games-switch PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_game_switch_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
      endif()
      # Mutators at match start: none, then ridge-tough's commanders at 4000
      # with the layer mounted, then none again with the first health back,
      # then ridge-commander-boom stopping the start and leaving no layer.
      set(oa_mutator_layer_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-layer")
      file(MAKE_DIRECTORY "${oa_mutator_layer_dir}")
      add_test(NAME native-mutator-layer COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-layer
        --mutator "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-tough"
        --mutator "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-commander-boom"
        --preferences-file "${oa_mutator_layer_dir}/mutator-layer.conf")
      set_tests_properties(native-mutator-layer PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_layer_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Four made-up packages, written by the check beside the preferences
      # file, against the installed game. The verdicts file is in that run's
      # Cache folder. Asking again reads the file. A changed option runs
      # again, and a file of garbage is ignored and rewritten. Each run
      # starts from a clean folder, so no verdict is remembered from the last.
      set(oa_mutator_verdicts_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-verdicts")
      file(MAKE_DIRECTORY "${oa_mutator_verdicts_dir}")
      add_test(NAME mutator-verdicts-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mutator_verdicts_dir}/Open Annihilation"
        "${oa_mutator_verdicts_dir}/ridge-verdict-health"
        "${oa_mutator_verdicts_dir}/ridge-verdict-quiet"
        "${oa_mutator_verdicts_dir}/ridge-verdict-stop"
        "${oa_mutator_verdicts_dir}/ridge-verdict-bad"
        "${oa_mutator_verdicts_dir}/mutator-verdicts.conf")
      set_tests_properties(mutator-verdicts-clean PROPERTIES FIXTURES_SETUP mutator-verdicts-clean)
      add_test(NAME native-mutator-verdicts COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-verdicts
        --preferences-file "${oa_mutator_verdicts_dir}/mutator-verdicts.conf")
      set_tests_properties(native-mutator-verdicts PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_verdicts_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mutator-verdicts-clean)
      # Two made-up mutators each multiply commander turn rate and worker
      # time. The dry run stays compatible and notes each field held at 32767.
      set(oa_mutator_dry_run_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-dry-run")
      file(MAKE_DIRECTORY "${oa_mutator_dry_run_dir}")
      add_test(NAME mutator-dry-run-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mutator_dry_run_dir}/Open Annihilation"
        "${oa_mutator_dry_run_dir}/ridge-hold-wide"
        "${oa_mutator_dry_run_dir}/ridge-hold-again"
        "${oa_mutator_dry_run_dir}/mutator-dry-run.conf")
      set_tests_properties(mutator-dry-run-clean PROPERTIES FIXTURES_SETUP mutator-dry-run-clean)
      add_test(NAME native-mutator-dry-run COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-dry-run
        --preferences-file "${oa_mutator_dry_run_dir}/mutator-dry-run.conf")
      set_tests_properties(native-mutator-dry-run PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_dry_run_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mutator-dry-run-clean)
      # A recorded loadout: refusals, one match of ridge-art-a, an empty
      # recording, a list chosen while a match is running, and a start that
      # throws. Both packages are installed; ridge-commander-boom is a folder.
      set(oa_replay_loadout_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/replay-loadout")
      set(oa_replay_loadout_user "${oa_replay_loadout_dir}/user")
      file(MAKE_DIRECTORY "${oa_replay_loadout_user}/Mutators")
      file(COPY "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-tough"
        DESTINATION "${oa_replay_loadout_user}/Mutators")
      file(COPY "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-art-a"
        DESTINATION "${oa_replay_loadout_user}/Mutators")
      file(COPY "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages/ridge-commander-boom"
        DESTINATION "${oa_replay_loadout_dir}")
      file(WRITE "${oa_replay_loadout_user}/Mutators/ridge-art-a/.oa-origin.yaml"
        "# Written by Open Annihilation when it installed this folder; not part of the package.\n"
        "oa-origin: 1\n"
        "origin: file\n"
        "sha256: \"a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90\"\n"
        "installed: \"2026-10-21\"\n")
      file(WRITE "${oa_replay_loadout_user}/Mutators/ridge-tough/.oa-origin.yaml"
        "# Written by Open Annihilation when it installed this folder; not part of the package.\n"
        "oa-origin: 1\n"
        "origin: file\n"
        "sha256: \"0f1e2d3c4b5a69788796a5b4c3d2e1f00f1e2d3c4b5a69788796a5b4c3d2e1f0\"\n"
        "installed: \"2026-10-21\"\n")
      add_test(NAME native-replay-loadout COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-replay-loadout
        --user-folder "${oa_replay_loadout_user}"
        --mutator ridge-tough --mutator ridge-art-a
        --preferences-file "${oa_replay_loadout_dir}/replay-loadout.conf")
      set_tests_properties(native-replay-loadout PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_replay_loadout_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The player's own folder beside the check's preferences file: saved
      # games where earlier versions kept them, beside the preferences file
      # and loose in Saves, moved into Saves/default once, one named as a
      # saved game there kept beside it, a mod's into its own folder; saved
      # games read from the earlier folders while they are there; a save, a
      # screenshot and a film in the folders of the mod played, without a
      # mod and with a made-up one; the notice of the moves shown once over
      # the main menu in the settings dialog's look, its Open folder button
      # and Enter; and the settings' Your files buttons and the Mods
      # folder's mods, through a recorded opener.
      set(oa_user_folder_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/user-folder")
      file(MAKE_DIRECTORY "${oa_user_folder_dir}")
      add_test(NAME native-user-folder COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-user-folder
        --preferences-file "${oa_user_folder_dir}/user-folder.conf")
      set_tests_properties(native-user-folder PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_user_folder_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Each match reads gamedata/sidedata.tdf again. The scratch mod folder
      # starts empty; the check writes that file there between skirmishes.
      set(oa_side_data_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/side-data-per-match")
      file(MAKE_DIRECTORY "${oa_side_data_dir}")
      file(MAKE_DIRECTORY "${oa_side_data_dir}/mod")
      add_test(NAME native-side-data-per-match COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-side-data-per-match
        --mod-dir "${oa_side_data_dir}/mod"
        --preferences-file "${oa_side_data_dir}/side-data.conf")
      set_tests_properties(native-side-data-per-match PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_side_data_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A download button's picture is read for the match that is playing.
      # The scratch mod folder starts empty; the check writes a download
      # file and, between skirmishes, the button's GAF.
      set(oa_gadget_art_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/gadget-art-per-match")
      file(MAKE_DIRECTORY "${oa_gadget_art_dir}")
      file(MAKE_DIRECTORY "${oa_gadget_art_dir}/mod")
      add_test(NAME native-gadget-art-per-match COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-gadget-art-per-match
        --mod-dir "${oa_gadget_art_dir}/mod"
        --preferences-file "${oa_gadget_art_dir}/gadget-art.conf")
      set_tests_properties(native-gadget-art-per-match PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_gadget_art_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A unit's page whose picture has one frame, pressed: drawn without a
      # picture while held, the match playing on and the fault logged once.
      # The scratch mod folder starts empty; the check writes the unit, its
      # page and the page's GAF there, and removes them.
      set(oa_picture_frames_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/picture-frames")
      file(MAKE_DIRECTORY "${oa_picture_frames_dir}")
      file(MAKE_DIRECTORY "${oa_picture_frames_dir}/mod")
      add_test(NAME native-picture-frames COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-picture-frames
        --mod-dir "${oa_picture_frames_dir}/mod"
        --preferences-file "${oa_picture_frames_dir}/picture-frames.conf")
      set_tests_properties(native-picture-frames PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_picture_frames_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "picture frames check: passed")
      # A builder whose page 2 has no GUI file: the side's download page stands
      # in, with the download entries' units; with that page unreadable too,
      # page 2 is passed over, the match plays on and the fault is logged
      # once. The scratch mod folder starts empty; the check writes the unit,
      # its page 1, its download entries and the empty download page there,
      # and removes them.
      set(oa_build_page_fallback_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/build-page-fallback")
      file(MAKE_DIRECTORY "${oa_build_page_fallback_dir}")
      file(MAKE_DIRECTORY "${oa_build_page_fallback_dir}/mod")
      add_test(NAME native-build-page-fallback COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-build-page-fallback
        --mod-dir "${oa_build_page_fallback_dir}/mod"
        --preferences-file "${oa_build_page_fallback_dir}/build-page-fallback.conf")
      set_tests_properties(native-build-page-fallback PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_build_page_fallback_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "build page fallback check: passed")
      # SINGLE.GUI when a side has a campaign, and when a folder hides every
      # campaign file with an empty file of the same name. New Campaign stays
      # shown and is greyed only when neither side has a campaign; Any Mission
      # is hidden then.
      set(oa_single_player_offers_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/single-player-offers")
      file(MAKE_DIRECTORY "${oa_single_player_offers_dir}")
      add_test(NAME native-single-player-offers COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-single-player-offers
        --preferences-file "${oa_single_player_offers_dir}/offers.conf")
      set_tests_properties(native-single-player-offers PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_single_player_offers_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "campaigns yes, new campaign offered")
      set(oa_hidden_campaigns_mod
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/single-player-offers/hidden/mod")
      file(MAKE_DIRECTORY "${oa_hidden_campaigns_mod}/camps")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Arm Campaign.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Core Campaign.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Arm Campaign - Core Contingency .tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Core Campaign - Core Contingency .tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Krogoth Encounter.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Example.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Arm Very Short.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Arm Short.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Arm Medium.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Arm Long.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Core Very Short.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Core Short.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Core Medium.tdf" "")
      file(WRITE "${oa_hidden_campaigns_mod}/camps/Battle Tactics - Core Long.tdf" "")
      set(oa_hidden_campaigns_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/single-player-offers/hidden")
      add_test(NAME native-single-player-offers-hidden COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-single-player-offers
        --mod-dir "${oa_hidden_campaigns_mod}"
        --preferences-file "${oa_hidden_campaigns_dir}/offers.conf")
      set_tests_properties(native-single-player-offers-hidden PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_hidden_campaigns_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "campaigns no, new campaign greyed, any mission hidden")
      # SINGLE.GUI of a mod folder that leaves New Campaign at the top and
      # moves the buttons under it up, Previous Menu over the bone's square,
      # with Any Mission's record hidden where the full game has it: the
      # bone shows clear of every button and without its backdrop.
      set(oa_raised_menu_mod
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/single-player-offers/raised/mod")
      file(MAKE_DIRECTORY "${oa_raised_menu_mod}/guis")
      set(oa_raised_menu_gui "[GADGET0]\n{\n[COMMON]\n{\nid=0;\nassoc=205;\nname=HEADER;\n")
      string(APPEND oa_raised_menu_gui "xpos=0;\nypos=0;\nwidth=640;\nheight=480;\n")
      string(APPEND oa_raised_menu_gui "attribs=0;\ncolorf=0;\ncolorb=0;\ntexturenumber=0;\n")
      string(APPEND oa_raised_menu_gui "fontnumber=0;\nactive=1;\ncommonattribs=0;\n}\n")
      string(APPEND oa_raised_menu_gui "totalgadgets=6;\ndefaultfocus=NewCamp;\n}\n")
      set(oa_raised_menu_index 1)
      foreach(oa_raised_record
          "NewCamp|98|New Campaign|78|2|118|18|447|1"
          "Skirmish|140|Skirmish|83|2|118|18|447|1"
          "Options|182|Options|79|2|118|18|447|1"
          "LoadGame|224|Load Game|76|2|118|18|447|1"
          "PrevMenu|329|Previous Menu|80|2|118|18|447|1"
          "AnyMsn|292||0|1026|47|42|483|0")
        string(REPLACE "|" ";" oa_raised_fields "${oa_raised_record}")
        list(GET oa_raised_fields 0 oa_raised_name)
        list(GET oa_raised_fields 1 oa_raised_y)
        list(GET oa_raised_fields 2 oa_raised_text)
        list(GET oa_raised_fields 3 oa_raised_key)
        list(GET oa_raised_fields 4 oa_raised_attribs)
        list(GET oa_raised_fields 5 oa_raised_width)
        list(GET oa_raised_fields 6 oa_raised_height)
        list(GET oa_raised_fields 7 oa_raised_x)
        list(GET oa_raised_fields 8 oa_raised_active)
        string(APPEND oa_raised_menu_gui
          "[GADGET${oa_raised_menu_index}]\n{\nstatus=0;\ntext=${oa_raised_text};\n"
          "quickkey=${oa_raised_key};\ngrayedout=0;\n[COMMON]\n{\nid=1;\nassoc=243;\n"
          "name=${oa_raised_name};\nxpos=${oa_raised_x};\nypos=${oa_raised_y};\n"
          "width=${oa_raised_width};\nheight=${oa_raised_height};\n"
          "attribs=${oa_raised_attribs};\ncolorf=15;\ncolorb=0;\ntexturenumber=0;\n"
          "fontnumber=0;\nactive=${oa_raised_active};\ncommonattribs=0;\n}\n}\n")
        math(EXPR oa_raised_menu_index "${oa_raised_menu_index} + 1")
      endforeach()
      file(WRITE "${oa_raised_menu_mod}/guis/SINGLE.GUI" "${oa_raised_menu_gui}")
      set(oa_raised_menu_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/single-player-offers/raised")
      add_test(NAME native-single-player-offers-raised COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-single-player-offers
        --mod-dir "${oa_raised_menu_mod}"
        --preferences-file "${oa_raised_menu_dir}/offers.conf")
      set_tests_properties(native-single-player-offers-raised PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_raised_menu_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "the bone at 483,2[0-9][0-9] meets no record")
      # The progress dialog: a short job shows nothing, a long spinner and a
      # long bar animate and close with no input, the four languages have
      # the lines, and pictures of both states are written at three sizes.
      set(oa_progress_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/progress")
      file(MAKE_DIRECTORY "${oa_progress_dir}")
      add_test(NAME native-progress COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-progress
        --preferences-file "${oa_progress_dir}/progress.conf"
        --user-folder "${oa_progress_dir}/Open Annihilation")
      set_tests_properties(native-progress PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_progress_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The background check for a new release: a feed served here, once a
      # day, not during a match, and not with nobody watching unless a feed
      # was named.
      set(oa_engine_feed_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/engine-feed")
      file(MAKE_DIRECTORY "${oa_engine_feed_dir}")
      add_test(NAME native-engine-feed COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-engine-feed
        --user-folder "${oa_engine_feed_dir}/Open Annihilation"
        --data-dir "${oa_engine_feed_dir}/data"
        --preferences-file "${oa_engine_feed_dir}/engine-feed.conf")
      set_tests_properties(native-engine-feed PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_engine_feed_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The question a verified release asks: notes in the language shown,
      # waiting out a match, a message and Settings, and the three buttons.
      set(oa_update_offer_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/update-offer")
      file(MAKE_DIRECTORY "${oa_update_offer_dir}")
      file(WRITE "${oa_update_offer_dir}/update-offer.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"de\"\n")
      add_test(NAME native-update-offer COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-update-offer
        --user-folder "${oa_update_offer_dir}/Open Annihilation"
        --data-dir "${oa_update_offer_dir}/data"
        --preferences-file "${oa_update_offer_dir}/update-offer.conf")
      set_tests_properties(native-update-offer PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_update_offer_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The download, the ready prompt and the hand-off. One process for each
      # part, so a resumed file, a bad file, the Updated notice and a quit
      # with no offer do not share a folder.
      set(oa_update_download_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/update-download")
      file(MAKE_DIRECTORY "${oa_update_download_dir}")
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        add_test(NAME native-update-download COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_update_download.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --work-dir "${oa_update_download_dir}")
        set_tests_properties(native-update-download PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_update_download_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      endif()
      # Confirming a version, the roll-back prompt, ROLL BACK and the guard
      # leaving a check's start uncounted. Each part has its own state file.
      set(oa_update_roll_back_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/update-roll-back")
      file(MAKE_DIRECTORY "${oa_update_roll_back_dir}")
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        add_test(NAME native-update-roll-back COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_update_roll_back.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --work-dir "${oa_update_roll_back_dir}")
        set_tests_properties(native-update-roll-back PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_update_roll_back_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      endif()
      # One evicted archive's read is held. The window keeps drawing the iCloud
      # line in the stored language, and the folder step then continues. Off
      # macOS no file is evicted, and the line never names iCloud.
      set(oa_icloud_wait_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/icloud-wait")
      file(MAKE_DIRECTORY "${oa_icloud_wait_dir}")
      file(WRITE "${oa_icloud_wait_dir}/icloud-wait.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"de\"\n")
      add_test(NAME native-startup-icloud-wait COMMAND oa-game
        --skip-intro --mute --check-icloud-wait
        --preferences-file "${oa_icloud_wait_dir}/icloud-wait.conf"
        --user-folder "${oa_icloud_wait_dir}/Open Annihilation")
      set_tests_properties(native-startup-icloud-wait PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_icloud_wait_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The Library switches the mod thirteen times, between no mod and two test
      # profiles it writes into the player's own Mods folder: each switch
      # stores the mod and builds the game afresh on the same window, which
      # plays the mod chosen, shown as played; what the heap holds
      # as the last round's runs reach the main menu stays level with the
      # second round's after the first start.
      set(oa_mod_switch_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mod-switch")
      file(MAKE_DIRECTORY "${oa_mod_switch_dir}")
      add_test(NAME native-mod-switch COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mod-switch
        --preferences-file "${oa_mod_switch_dir}/mod-switch.conf"
        --user-folder "${oa_mod_switch_dir}/Open Annihilation")
      set_tests_properties(native-mod-switch PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mod_switch_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      if(APPLE)
        # A freed frame can back a smaller live allocation without shrinking.
        # Keep its oversized capacity out of this retained-allocation check.
        set_property(TEST native-mod-switch APPEND PROPERTY ENVIRONMENT "MallocLargeCache=0")
      endif()
      # Two map packs written into the player's own Maps folder: one whose
      # map fits, listed after the base maps, mounted alone when it is chosen,
      # unmounted for a base map, played for 30 ticks with its files readable
      # and unmounted when the match ends; and one whose feature the game
      # already defines, left out of the list and the picker, and refused
      # when it is chosen by name.
      set(oa_map_packs_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-packs")
      file(MAKE_DIRECTORY "${oa_map_packs_dir}")
      add_test(NAME native-map-packs COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-map-packs
        --preferences-file "${oa_map_packs_dir}/map-packs.conf"
        --user-folder "${oa_map_packs_dir}/Open Annihilation")
      set_tests_properties(native-map-packs PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_map_packs_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The map browser over the skirmish map picker: the map pack check's two
      # packs in a player's folder of its own, every built-in registry off so
      # that nothing is fetched, and at 640x480, 1280x720, 1920x1080 and
      # 2560x1440 More maps…, the browser's size class, columns and window,
      # its installed maps, its search, the clashing map greyed with its
      # reason, and Select moving SELMAP's selection. Then, as the run is one
      # nobody watches, a map pack posted as the download queue hands one
      # over waits in the inbox while the browser is closed and installs with
      # no prompt while it shows. Last it hosts a battle room alone on any
      # free DirectPlay port and checks More maps… over the room's map
      # dialog. It leaves each size's frame in its folder for review. Each
      # run starts from a clean folder.
      set(oa_map_browser_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-browser")
      file(MAKE_DIRECTORY "${oa_map_browser_dir}")
      add_test(NAME map-browser-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_map_browser_dir}/Open Annihilation" "${oa_map_browser_dir}/files"
        "${oa_map_browser_dir}/data" "${oa_map_browser_dir}/map-browser.conf")
      set_tests_properties(map-browser-clean PROPERTIES FIXTURES_SETUP map-browser-clean)
      add_test(NAME native-map-browser COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-map-browser --dplay-port 0
        --preferences-file "${oa_map_browser_dir}/map-browser.conf"
        --user-folder "${oa_map_browser_dir}/Open Annihilation"
        --data-dir "${oa_map_browser_dir}/data")
      set_tests_properties(native-map-browser PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_map_browser_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED map-browser-clean)
      # The key editor over Settings at 640x480, 1280x720 and 1920x1080, then
      # the list's edits, the save, a paused skirmish and Developer Mode.
      # Each run starts from a clean folder, so the player's own layout is
      # the one this run saves.
      set(oa_key_editor_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-editor")
      file(MAKE_DIRECTORY "${oa_key_editor_dir}")
      add_test(NAME key-editor-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_key_editor_dir}/Open Annihilation" "${oa_key_editor_dir}/key-editor.conf")
      set_tests_properties(key-editor-clean PROPERTIES FIXTURES_SETUP key-editor-clean)
      add_test(NAME native-key-editor COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-key-editor
        --preferences-file "${oa_key_editor_dir}/key-editor.conf"
        --user-folder "${oa_key_editor_dir}/Open Annihilation")
      set_tests_properties(native-key-editor PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_editor_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED key-editor-clean)
      # The playback bar over a short recorded skirmish, at 640x480, 1280x720
      # and 1920x1080, the arrow over it and the match's cursor on the
      # battlefield beyond it and where it was once it hides,
      # and the players' stats at the top right there and on a
      # phone; the in-game menu's Save Game, offered in the skirmish and
      # greyed in its replay; the camera a player's view moves onto their
      # commander. Each run starts from a clean folder.
      set(oa_replay_viewer_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/replay-viewer")
      file(MAKE_DIRECTORY "${oa_replay_viewer_dir}")
      add_test(NAME replay-viewer-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_replay_viewer_dir}/Open Annihilation" "${oa_replay_viewer_dir}/replay-viewer.conf"
        "${oa_replay_viewer_dir}/replay-viewer.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-640x480.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-640x480-de.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-1280x720.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-1920x1080.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-852x393-phone.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-1280x720-player.ppm"
        "${oa_replay_viewer_dir}/replay-viewer-game-menu.ppm")
      set_tests_properties(replay-viewer-clean PROPERTIES FIXTURES_SETUP replay-viewer-clean)
      add_test(NAME native-replay-viewer COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-replay-viewer
        --snapshot "${oa_replay_viewer_dir}/replay-viewer.ppm"
        --preferences-file "${oa_replay_viewer_dir}/replay-viewer.conf"
        --user-folder "${oa_replay_viewer_dir}/Open Annihilation")
      set_tests_properties(native-replay-viewer PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_replay_viewer_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED replay-viewer-clean)
      # The keys overlay beside the side column, the order and build cell
      # badges, the help lines, the rotate hint and the latch chips, on a
      # skirmish whose mod turns buildings: the check gives the mod's folder
      # a light laser tower with four facings. Then the overlays' places:
      # Settings' Move overlays turned on, Arrange… placing the keys overlay,
      # the latch chips and the chat line on a picture of the match, kept for
      # the size class, Cancel and Reset, the overlays at their places in a
      # second skirmish and back at their own with Move overlays off, and the
      # in-game menu's OA Settings button. --snapshot writes
      # keys-overlay-<w>x<h>.ppm, key-badges-<w>x<h>.ppm,
      # arrange-overlays-<w>x<h>.ppm, overlays-placed-<w>x<h>.ppm,
      # ingame-menu-<w>x<h>.ppm, rounded-settings-<w>x<h>.ppm and the rest
      # the clean fixture names. Each run starts from a clean folder.
      # The mod's profile stays.
      set(oa_keys_overlay_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/keys-overlay")
      file(MAKE_DIRECTORY "${oa_keys_overlay_dir}/mod")
      file(WRITE "${oa_keys_overlay_dir}/mod/oamod.yaml"
        "oamod: 1\n"
        "id: ridge\n"
        "name: Ridge\n"
        "version: \"28.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-27, packager: Open Annihilation}\n"
        "data-keys:\n"
        "  unit:\n"
        "    Rotations: units.build-facings\n"
        "hacks:\n"
        "  ui.build-tools: true\n"
        "  ui.build-preview: true\n"
        "  units.build-rotation: true\n")
      add_test(NAME keys-overlay-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_keys_overlay_dir}/Open Annihilation" "${oa_keys_overlay_dir}/keys-overlay.conf"
        "${oa_keys_overlay_dir}/keys-overlay.ppm"
        "${oa_keys_overlay_dir}/keys-overlay-640x480.ppm"
        "${oa_keys_overlay_dir}/keys-overlay-1280x720.ppm"
        "${oa_keys_overlay_dir}/keys-overlay-1920x1080.ppm"
        "${oa_keys_overlay_dir}/key-badges-640x480.ppm"
        "${oa_keys_overlay_dir}/key-badges-1280x720.ppm"
        "${oa_keys_overlay_dir}/key-badges-1920x1080.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-640x480.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-800x600.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-1280x720.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-modern-640x480.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-modern-800x600.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-modern-1280x720.ppm"
        "${oa_keys_overlay_dir}/arrange-overlays-match-1280x720.ppm"
        "${oa_keys_overlay_dir}/overlays-placed-640x480.ppm"
        "${oa_keys_overlay_dir}/overlays-placed-1280x720.ppm"
        "${oa_keys_overlay_dir}/chips-placed-640x480.ppm"
        "${oa_keys_overlay_dir}/chips-placed-1280x720.ppm"
        "${oa_keys_overlay_dir}/overlays-default-1280x720.ppm"
        "${oa_keys_overlay_dir}/ingame-menu-640x480.ppm"
        "${oa_keys_overlay_dir}/ingame-menu-1280x720.ppm"
        "${oa_keys_overlay_dir}/rounded-settings-640x480.ppm"
        "${oa_keys_overlay_dir}/rounded-settings-1280x720.ppm"
        "${oa_keys_overlay_dir}/mod/units")
      set_tests_properties(keys-overlay-clean PROPERTIES FIXTURES_SETUP keys-overlay-clean)
      add_test(NAME native-keys-overlay COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-keys-overlay
        --snapshot "${oa_keys_overlay_dir}/keys-overlay.ppm"
        --mod-dir "${oa_keys_overlay_dir}/mod"
        --preferences-file "${oa_keys_overlay_dir}/keys-overlay.conf"
        --user-folder "${oa_keys_overlay_dir}/Open Annihilation")
      set_tests_properties(native-keys-overlay PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_keys_overlay_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED keys-overlay-clean FIXTURES_SETUP keys-overlay-arranged)
      # The game started again on the places native-keys-overlay arranged,
      # Move overlays on: the keys overlay and the chat line show where they
      # were left.
      add_test(NAME native-keys-overlay-restart COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-keys-overlay
        --mod-dir "${oa_keys_overlay_dir}/mod"
        --preferences-file "${oa_keys_overlay_dir}/keys-overlay.conf"
        --user-folder "${oa_keys_overlay_dir}/Open Annihilation")
      set_tests_properties(native-keys-overlay-restart PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_keys_overlay_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED keys-overlay-arranged)
      # 3.1c's Ctrl+letter keys, Ctrl+Shift+R and P, a group key and Primary+/,
      # each pressed as the system sends it: the selection each makes from
      # the units' Category words, the radar rings on the minimap and the
      # keys overlay.
      set(oa_selection_keys_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/selection-keys")
      file(MAKE_DIRECTORY "${oa_selection_keys_dir}")
      add_test(NAME native-selection-keys COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-selection-keys
        --preferences-file "${oa_selection_keys_dir}/selection-keys.conf")
      set_tests_properties(native-selection-keys PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_selection_keys_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Capturing a chord, a clash, Escape held for a second, and a draft
      # clash's card, over a paused skirmish. Each run starts from a clean
      # folder. --snapshot writes key-capture-<w>x<h>.ppm and
      # key-clash-<w>x<h>.ppm beside the named file.
      set(oa_key_capture_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-capture")
      file(MAKE_DIRECTORY "${oa_key_capture_dir}")
      add_test(NAME key-capture-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_key_capture_dir}/Open Annihilation" "${oa_key_capture_dir}/key-capture.conf"
        "${oa_key_capture_dir}/key-capture.ppm"
        "${oa_key_capture_dir}/key-capture-640x480.ppm" "${oa_key_capture_dir}/key-capture-1280x720.ppm"
        "${oa_key_capture_dir}/key-capture-1920x1080.ppm"
        "${oa_key_capture_dir}/key-clash-640x480.ppm" "${oa_key_capture_dir}/key-clash-1280x720.ppm"
        "${oa_key_capture_dir}/key-clash-1920x1080.ppm")
      set_tests_properties(key-capture-clean PROPERTIES FIXTURES_SETUP key-capture-clean)
      add_test(NAME native-key-capture COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-key-capture
        --snapshot "${oa_key_capture_dir}/key-capture.ppm"
        --preferences-file "${oa_key_capture_dir}/key-capture.conf"
        --user-folder "${oa_key_capture_dir}/Open Annihilation")
      set_tests_properties(native-key-capture PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_capture_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED key-capture-clean)
      # Sharing, pasting and importing a layout, then a dropped file that is
      # refused and one that is installed. Each run starts from a clean
      # folder. --snapshot writes key-share-<w>x<h>.ppm, key-paste-<w>x<h>.ppm
      # and key-import-<w>x<h>.ppm beside the named file.
      set(oa_key_share_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-share")
      file(MAKE_DIRECTORY "${oa_key_share_dir}")
      add_test(NAME key-share-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_key_share_dir}/Open Annihilation" "${oa_key_share_dir}/key-share.conf"
        "${oa_key_share_dir}/key-share.ppm"
        "${oa_key_share_dir}/key-share-640x480.ppm" "${oa_key_share_dir}/key-share-1280x720.ppm"
        "${oa_key_share_dir}/key-share-1920x1080.ppm"
        "${oa_key_share_dir}/key-paste-640x480.ppm" "${oa_key_share_dir}/key-paste-1280x720.ppm"
        "${oa_key_share_dir}/key-paste-1920x1080.ppm"
        "${oa_key_share_dir}/key-import-640x480.ppm" "${oa_key_share_dir}/key-import-1280x720.ppm"
        "${oa_key_share_dir}/key-import-1920x1080.ppm")
      set_tests_properties(key-share-clean PROPERTIES FIXTURES_SETUP key-share-clean)
      add_test(NAME native-key-share COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-key-share
        --snapshot "${oa_key_share_dir}/key-share.ppm"
        --preferences-file "${oa_key_share_dir}/key-share.conf"
        --user-folder "${oa_key_share_dir}/Open Annihilation")
      set_tests_properties(native-key-share PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_share_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED key-share-clean)
      # The key editor's keyboard and mouse at 640x480, 1280x720 and 1920x1080.
      # --snapshot writes key-keyboard-<w>x<h>.ppm and key-mouse-<w>x<h>.ppm
      # beside the named file. Each run starts from a clean folder.
      set(oa_key_views_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-views")
      file(MAKE_DIRECTORY "${oa_key_views_dir}")
      add_test(NAME key-views-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_key_views_dir}/Open Annihilation" "${oa_key_views_dir}/key-views.conf"
        "${oa_key_views_dir}/key-views.ppm"
        "${oa_key_views_dir}/key-keyboard-640x480.ppm" "${oa_key_views_dir}/key-keyboard-1280x720.ppm"
        "${oa_key_views_dir}/key-keyboard-1920x1080.ppm"
        "${oa_key_views_dir}/key-mouse-640x480.ppm" "${oa_key_views_dir}/key-mouse-1280x720.ppm"
        "${oa_key_views_dir}/key-mouse-1920x1080.ppm")
      set_tests_properties(key-views-clean PROPERTIES FIXTURES_SETUP key-views-clean)
      add_test(NAME native-key-views COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-key-views
        --snapshot "${oa_key_views_dir}/key-views.ppm"
        --preferences-file "${oa_key_views_dir}/key-views.conf"
        --user-folder "${oa_key_views_dir}/Open Annihilation")
      set_tests_properties(native-key-views PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_views_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED key-views-clean)
      # The mutator picker over the main menu, on a feed of made-up mutators,
      # at 640x480, 1280x720, 1920x1080 and 2560x1440: the mended On order,
      # every row's grip and switch, one download and the waiting words, the
      # turn-off question, a drag, the set USE THESE hands back, CANCEL
      # handing nothing, and the verdict chip. It leaves each size's frame
      # in its folder for review. Every built-in registry is off, so nothing
      # is fetched. Each run starts from a clean folder.
      set(oa_mutator_picker_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-picker")
      file(MAKE_DIRECTORY "${oa_mutator_picker_dir}")
      add_test(NAME mutator-picker-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mutator_picker_dir}/Open Annihilation" "${oa_mutator_picker_dir}/files"
        "${oa_mutator_picker_dir}/data" "${oa_mutator_picker_dir}/mutator-picker.conf")
      set_tests_properties(mutator-picker-clean PROPERTIES FIXTURES_SETUP mutator-picker-clean)
      add_test(NAME native-mutator-picker COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-picker
        --preferences-file "${oa_mutator_picker_dir}/mutator-picker.conf"
        --user-folder "${oa_mutator_picker_dir}/Open Annihilation"
        --data-dir "${oa_mutator_picker_dir}/data")
      set_tests_properties(native-mutator-picker PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_picker_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mutator-picker-clean)
      # The brain picker over the main menu, on a feed of made-up brains,
      # at 640x480, 1280x720, 1920x1080 and 2560x1440: the row order, a
      # locked row, the level, USE THIS, every computer seat, CANCEL, the
      # keys and the controller. It leaves each size's frame in its folder
      # for review. Every built-in registry is off, so nothing is fetched.
      # Each run starts from a clean folder.
      set(oa_brain_picker_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/brain-picker")
      file(MAKE_DIRECTORY "${oa_brain_picker_dir}")
      add_test(NAME brain-picker-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_brain_picker_dir}/Open Annihilation" "${oa_brain_picker_dir}/files"
        "${oa_brain_picker_dir}/data" "${oa_brain_picker_dir}/brain-picker.conf")
      set_tests_properties(brain-picker-clean PROPERTIES FIXTURES_SETUP brain-picker-clean)
      add_test(NAME native-brain-picker COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-brain-picker
        --preferences-file "${oa_brain_picker_dir}/brain-picker.conf"
        --user-folder "${oa_brain_picker_dir}/Open Annihilation"
        --data-dir "${oa_brain_picker_dir}/data")
      set_tests_properties(native-brain-picker PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_brain_picker_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED brain-picker-clean)
      # Each computer row's brain button on the skirmish setup, at 640x480
      # and 1280x720: the label, the place beside Energy, Tab, the picker,
      # the hover card and the brains a start seats. It leaves each size's
      # frame in its folder for review. Every built-in registry is off, so
      # nothing is fetched. Each run starts from a clean folder.
      set(oa_brain_seats_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/brain-seats")
      file(MAKE_DIRECTORY "${oa_brain_seats_dir}")
      add_test(NAME brain-seats-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_brain_seats_dir}/Open Annihilation" "${oa_brain_seats_dir}/files"
        "${oa_brain_seats_dir}/data" "${oa_brain_seats_dir}/brain-seats.conf")
      set_tests_properties(brain-seats-clean PROPERTIES FIXTURES_SETUP brain-seats-clean)
      add_test(NAME native-brain-seat-buttons COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-brain-seat-buttons
        --preferences-file "${oa_brain_seats_dir}/brain-seats.conf"
        --user-folder "${oa_brain_seats_dir}/Open Annihilation"
        --data-dir "${oa_brain_seats_dir}/data")
      set_tests_properties(native-brain-seat-buttons PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_brain_seats_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED brain-seats-clean)
      # The campaign's brain button on NEWGAME and Any Mission, at 640x480
      # and 1280x720: the place under Difficulty, the label, Tab, the picker,
      # the brain the first mission seats and the seat a loaded campaign save
      # leaves. It leaves each screen's frame in its folder for review. Every
      # built-in registry is off, so nothing is fetched. Each run starts from
      # a clean folder.
      set(oa_brain_campaign_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/brain-campaign")
      file(MAKE_DIRECTORY "${oa_brain_campaign_dir}")
      add_test(NAME brain-campaign-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_brain_campaign_dir}/Open Annihilation" "${oa_brain_campaign_dir}/files"
        "${oa_brain_campaign_dir}/data" "${oa_brain_campaign_dir}/brain-campaign.conf")
      set_tests_properties(brain-campaign-clean PROPERTIES FIXTURES_SETUP brain-campaign-clean)
      add_test(NAME native-brain-campaign COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-brain-campaign
        --preferences-file "${oa_brain_campaign_dir}/brain-campaign.conf"
        --user-folder "${oa_brain_campaign_dir}/Open Annihilation"
        --data-dir "${oa_brain_campaign_dir}/data")
      set_tests_properties(native-brain-campaign PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_brain_campaign_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED brain-campaign-clean)
      # Start without a mutator that stopped a skirmish, the question after a
      # crash, Get mutators over the picker, and the host's "The game did not
      # start". A scratch user folder holds two made-up mutators. Each run
      # starts from a clean folder.
      set(oa_mutator_prompts_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-prompts")
      file(MAKE_DIRECTORY "${oa_mutator_prompts_dir}")
      add_test(NAME mutator-prompts-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mutator_prompts_dir}/Open Annihilation" "${oa_mutator_prompts_dir}/files"
        "${oa_mutator_prompts_dir}/data" "${oa_mutator_prompts_dir}/mutator-prompts.conf")
      set_tests_properties(mutator-prompts-clean PROPERTIES FIXTURES_SETUP mutator-prompts-clean)
      add_test(NAME native-mutator-prompts COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-prompts
        --preferences-file "${oa_mutator_prompts_dir}/mutator-prompts.conf"
        --user-folder "${oa_mutator_prompts_dir}/Open Annihilation"
        --data-dir "${oa_mutator_prompts_dir}/data")
      set_tests_properties(native-mutator-prompts PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_prompts_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mutator-prompts-clean)
      # A skirmish Steady Commander plays, saved and loaded with its state,
      # a save with no brain, a newer brain that leaves the state out, and
      # the missing-brain question. A scratch user folder holds the brain.
      # Each run starts from a clean folder.
      set(oa_saved_brains_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/saved-brains")
      file(MAKE_DIRECTORY "${oa_saved_brains_dir}")
      add_test(NAME saved-brains-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_saved_brains_dir}/Open Annihilation" "${oa_saved_brains_dir}/files"
        "${oa_saved_brains_dir}/data" "${oa_saved_brains_dir}/saved-brains.conf")
      set_tests_properties(saved-brains-clean PROPERTIES FIXTURES_SETUP saved-brains-clean)
      add_test(NAME native-saved-brains COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-saved-brains
        --preferences-file "${oa_saved_brains_dir}/saved-brains.conf"
        --user-folder "${oa_saved_brains_dir}/Open Annihilation"
        --data-dir "${oa_saved_brains_dir}/data")
      set_tests_properties(native-saved-brains PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_saved_brains_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED saved-brains-clean)
      # Mutators on the skirmish setup and on NEWGAME, at 640x480 and
      # 1280x720: the button, as large as Previous Menu (on NEWGAME at the
      # head of Difficulty's column), and its line, Tab and Down,
      # the remembered set, Use these, Y, SELMAP keeping the set, and START
      # handing it on. A scratch preferences file holds Gatehouse with
      # Gatehouse Keep for skirmish and Fast Builders for the campaign. The
      # feed is the mutator picker's. It leaves each size's frames in its
      # folder for review. Each run starts from a clean folder.
      set(oa_mutator_button_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-button")
      file(MAKE_DIRECTORY "${oa_mutator_button_dir}")
      add_test(NAME mutator-button-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mutator_button_dir}/Open Annihilation" "${oa_mutator_button_dir}/files"
        "${oa_mutator_button_dir}/data" "${oa_mutator_button_dir}/mutator-button.conf")
      set_tests_properties(mutator-button-clean PROPERTIES FIXTURES_SETUP mutator-button-clean)
      add_test(NAME native-mutator-button COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-button
        --preferences-file "${oa_mutator_button_dir}/mutator-button.conf"
        --user-folder "${oa_mutator_button_dir}/Open Annihilation"
        --data-dir "${oa_mutator_button_dir}/data")
      set_tests_properties(native-mutator-button PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_button_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mutator-button-clean)
      # Mutators for the host of a battle room hosted alone, at 640x480 and
      # 1280x720: the button reads "Mutators", as large as Select Map, left
      # of the Enhanced Mode switch, its text "Mutators · off", Y opening
      # the remembered multiplayer set, Use these posting the turned-on
      # lines, turning them off posting the off line, the button staying
      # disabled while the room's options are locked, and, in a room laid
      # out as Total Mayhem's is, the button meeting no control and returning
      # beside the switch once the controls do. A scratch preferences
      # file holds Gatehouse with Gatehouse Keep. The feed is the mutator
      # picker's. It leaves each size's frame in its folder for review.
      # Each run starts from a clean folder.
      set(oa_mutator_room_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mutator-room")
      file(MAKE_DIRECTORY "${oa_mutator_room_dir}")
      add_test(NAME mutator-room-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mutator_room_dir}/Open Annihilation" "${oa_mutator_room_dir}/files"
        "${oa_mutator_room_dir}/data" "${oa_mutator_room_dir}/mutator-room.conf")
      set_tests_properties(mutator-room-clean PROPERTIES FIXTURES_SETUP mutator-room-clean)
      # The checks that host a game alone (mutator room, brain room, both
      # text fits) host on any free DirectPlay port (--dplay-port 0), so they
      # run beside each other and beside any other game on the machine.
      add_test(NAME native-mutator-room COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mutator-room --dplay-port 0
        --host --player-name Steve --game-name Ridge
        --preferences-file "${oa_mutator_room_dir}/mutator-room.conf"
        --user-folder "${oa_mutator_room_dir}/Open Annihilation"
        --data-dir "${oa_mutator_room_dir}/data")
      set_tests_properties(native-mutator-room PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mutator_room_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mutator-room-clean)
      # A battle room hosted alone, at 640x480 and 1280x720: no seat button
      # with no brain installed, Steady Commander remembered at firm, the
      # built-in player at Medium, and Lantern Scout on every computer this
      # machine runs. A scratch preferences file holds the remembered seat.
      # It leaves each size's frame in its folder for review. Each run
      # starts from a clean folder.
      set(oa_brain_room_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/brain-room")
      file(MAKE_DIRECTORY "${oa_brain_room_dir}")
      add_test(NAME brain-room-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_brain_room_dir}/Open Annihilation" "${oa_brain_room_dir}/files"
        "${oa_brain_room_dir}/data" "${oa_brain_room_dir}/brain-room.conf")
      set_tests_properties(brain-room-clean PROPERTIES FIXTURES_SETUP brain-room-clean)
      add_test(NAME native-brain-room COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-brain-room --dplay-port 0
        --host --player-name Steve --game-name Ridge
        --preferences-file "${oa_brain_room_dir}/brain-room.conf"
        --user-folder "${oa_brain_room_dir}/Open Annihilation"
        --data-dir "${oa_brain_room_dir}/data")
      set_tests_properties(native-brain-room PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_brain_room_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED brain-room-clean)
      # The battle room's Enhanced Mode switch for the host of a room hosted
      # alone, at 640x480 and 1280x720: the label "Enhanced Mode" over the
      # switch right of BATTLE ROOM, its right edge the player list's,
      # meeting no control; in rooms laid out afresh, the room's controls
      # moved into that strip as Total Mayhem's and TA Zero's GUIs put them,
      # the switch at a free place, still meeting no control nor Mutators,
      # and back once they return; its words, lamp and states (Off,
      # Revision 1, locked by a launch, a Boneyards room); a seated 3.1c Visitor and an
      # Open Annihilation Visitor without a revision each turning the room
      # Off with its line, and back to Revision 1 with one line as each
      # leaves; the lines and the waiting line beside START in each language
      # 3.1c ships with. It writes enhanced-room-<state>-<w>x<h>.png in its
      # folder for review. Each run starts from a clean folder.
      set(oa_enhanced_room_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/enhanced-room")
      file(MAKE_DIRECTORY "${oa_enhanced_room_dir}")
      add_test(NAME enhanced-room-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_enhanced_room_dir}/Open Annihilation" "${oa_enhanced_room_dir}/data"
        "${oa_enhanced_room_dir}/enhanced-room.conf")
      set_tests_properties(enhanced-room-clean PROPERTIES FIXTURES_SETUP enhanced-room-clean)
      add_test(NAME native-enhanced-room COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-enhanced-room --dplay-port 0
        --host --player-name Steve --game-name Ridge
        --preferences-file "${oa_enhanced_room_dir}/enhanced-room.conf"
        --user-folder "${oa_enhanced_room_dir}/Open Annihilation"
        --data-dir "${oa_enhanced_room_dir}/data")
      set_tests_properties(native-enhanced-room PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_enhanced_room_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED enhanced-room-clean)
      # The skirmish setup's Enhanced Mode switch at 640x480, 1280x720 and
      # 2560x1440: the label "Enhanced Mode" over the switch right of
      # SKIRMISH SETUP, at the head of the rules column with Commander's
      # edges, meeting no gadget; its words, lamp, card, Tab, Up, Return,
      # Space, the pad's A and a finger; Settings' choice turned and saved,
      # and shown by Settings both ways; a skirmish started On recording
      # Revision 1 and one started Off recording 3.1c's rules. A second run
      # with --enhanced-mode requires the switch grayed on the run's choice,
      # with Settings' lock words. Each writes enhanced-skirmish-<state>-
      # <w>x<h>.png in its folder for review, and starts from a clean folder.
      foreach(oa_enhanced_skirmish_run IN ITEMS enhanced-skirmish enhanced-skirmish-locked)
        set(oa_enhanced_skirmish_dir
          "${CMAKE_CURRENT_BINARY_DIR}/native-checks/${oa_enhanced_skirmish_run}")
        file(MAKE_DIRECTORY "${oa_enhanced_skirmish_dir}")
        add_test(NAME ${oa_enhanced_skirmish_run}-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
          "${oa_enhanced_skirmish_dir}/Open Annihilation" "${oa_enhanced_skirmish_dir}/data"
          "${oa_enhanced_skirmish_dir}/enhanced-skirmish.conf")
        set_tests_properties(${oa_enhanced_skirmish_run}-clean PROPERTIES
          FIXTURES_SETUP ${oa_enhanced_skirmish_run}-clean)
        set(oa_enhanced_skirmish_flag)
        if(oa_enhanced_skirmish_run STREQUAL "enhanced-skirmish-locked")
          set(oa_enhanced_skirmish_flag --enhanced-mode)
        endif()
        add_test(NAME native-${oa_enhanced_skirmish_run} COMMAND oa-game
          --game-dir "${OA_GAME_DIR}" --skip-intro --mute --check-enhanced-skirmish
          ${oa_enhanced_skirmish_flag}
          --preferences-file "${oa_enhanced_skirmish_dir}/enhanced-skirmish.conf"
          --user-folder "${oa_enhanced_skirmish_dir}/Open Annihilation"
          --data-dir "${oa_enhanced_skirmish_dir}/data")
        set_tests_properties(native-${oa_enhanced_skirmish_run} PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_enhanced_skirmish_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          FIXTURES_REQUIRED ${oa_enhanced_skirmish_run}-clean)
      endforeach()
      # A two-map pack installed from the check's own registry after the
      # skirmish list has been shown and the battle room's list has been
      # read. One stem has a space, an apostrophe and parentheses and the
      # catalogue records it as fitting the base game. The other map's files
      # fit too, and the catalogue records that as false, so it is left out.
      # A local mod with no origin then lists a map the table has no row for
      # when its files fit, and leaves one out when they do not. Uninstalling
      # removes both. The fitting map is played to its first frame and named
      # in a saved game. Each run starts from a clean folder. No game file is
      # committed: the check serves the pack itself.
      set(oa_map_pack_lists_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-pack-lists")
      file(MAKE_DIRECTORY "${oa_map_pack_lists_dir}")
      add_test(NAME map-pack-lists-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_map_pack_lists_dir}/Open Annihilation" "${oa_map_pack_lists_dir}/data"
        "${oa_map_pack_lists_dir}/map-pack-lists.conf")
      set_tests_properties(map-pack-lists-clean PROPERTIES FIXTURES_SETUP map-pack-lists-clean)
      add_test(NAME native-map-pack-lists COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-map-pack-lists
        --preferences-file "${oa_map_pack_lists_dir}/map-pack-lists.conf"
        --user-folder "${oa_map_pack_lists_dir}/Open Annihilation"
        --data-dir "${oa_map_pack_lists_dir}/data")
      set_tests_properties(native-map-pack-lists PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_map_pack_lists_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED map-pack-lists-clean)
      # A mod folder whose maps folder holds settings with no terrain, as
      # Total Mayhem ships for downloadable maps: check_settled for a map the
      # check writes as a pack, check_lonely for no map at all, and
      # check_unready, whose terrain is junk and whose schema has no start
      # positions. The two with no terrain are left out of the lists; the pack
      # map is listed and mounted with check_settled.ota over its own terrain;
      # check_unready shows the game's missing-terrain message in the picker.
      set(oa_mod_map_settings_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mod-map-settings")
      string(CONCAT oa_mod_map_settings_start
        "[GlobalHeader]\n{\nplanet=Green Planet;\nmemory=16 mb;\nSCHEMACOUNT=1;\n"
        "[Schema 0]\n{\nType=Network 1;\nSurfaceMetal=9;\nMohoMetal=40;\n[specials]\n{\n"
        "[special0]\n{\nspecialwhat=StartPos1;\nXPos=256;\nZPos=256;\n}\n"
        "[special1]\n{\nspecialwhat=StartPos2;\nXPos=768;\nZPos=768;\n}\n}\n}\n")
      file(MAKE_DIRECTORY "${oa_mod_map_settings_dir}/mod/maps")
      file(WRITE "${oa_mod_map_settings_dir}/mod/maps/check_settled.ota"
        "${oa_mod_map_settings_start}missionname=Settled by the Mod;\n"
        "missiondescription=The mod's own settings for this map.;\n"
        "numplayers=2, 4;\nsize=3 x 3;\n}\n")
      file(WRITE "${oa_mod_map_settings_dir}/mod/maps/check_lonely.ota"
        "${oa_mod_map_settings_start}missionname=Lonely;\nnumplayers=2;\n}\n")
      file(WRITE "${oa_mod_map_settings_dir}/mod/maps/check_unready.ota"
        "[GlobalHeader]\n{\nmissionname=Unready;\nnumplayers=2;\nSCHEMACOUNT=1;\n"
        "[Schema 0]\n{\nType=Network 1;\nSurfaceMetal=3;\n}\n}\n")
      file(WRITE "${oa_mod_map_settings_dir}/mod/maps/check_unready.tnt" "not a terrain\n")
      add_test(NAME mod-map-settings-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mod_map_settings_dir}/Open Annihilation" "${oa_mod_map_settings_dir}/data"
        "${oa_mod_map_settings_dir}/mod-map-settings.conf")
      set_tests_properties(mod-map-settings-clean PROPERTIES
        FIXTURES_SETUP mod-map-settings-clean)
      add_test(NAME native-mod-map-settings COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mod-dir "${oa_mod_map_settings_dir}/mod" --skip-intro --mute --check-mod-map-settings
        --preferences-file "${oa_mod_map_settings_dir}/mod-map-settings.conf"
        --user-folder "${oa_mod_map_settings_dir}/Open Annihilation"
        --data-dir "${oa_mod_map_settings_dir}/data")
      set_tests_properties(native-mod-map-settings PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mod_map_settings_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED mod-map-settings-clean)
      # A map whose header names 1,282 attribute cells. With no profile,
      # select_map returns 0 and the refusal is the larger-than sentence.
      # With limits.map-side at 2,040, select_map keeps the map. The check
      # writes the map into the mod folder. Each run starts from a clean
      # folder.
      set(oa_map_side_base_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-side-base")
      set(oa_map_side_raised_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-side-raised")
      file(MAKE_DIRECTORY "${oa_map_side_base_dir}/mod" "${oa_map_side_raised_dir}/mod")
      file(WRITE "${oa_map_side_raised_dir}/mod/oamod.yaml"
        "oamod: 1\n"
        "id: wide-map\n"
        "name: t\n"
        "version: \"1\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-04, packager: t}\n"
        "limits: {map-side: 2040}\n")
      add_test(NAME map-side-base-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_map_side_base_dir}/Open Annihilation" "${oa_map_side_base_dir}/data"
        "${oa_map_side_base_dir}/map-side.conf")
      set_tests_properties(map-side-base-clean PROPERTIES FIXTURES_SETUP map-side-base-clean)
      add_test(NAME native-map-side-base COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mod-dir "${oa_map_side_base_dir}/mod" --skip-intro --mute --check-map-side
        --preferences-file "${oa_map_side_base_dir}/map-side.conf"
        --user-folder "${oa_map_side_base_dir}/Open Annihilation"
        --data-dir "${oa_map_side_base_dir}/data")
      set_tests_properties(native-map-side-base PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_map_side_base_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED map-side-base-clean)
      add_test(NAME map-side-raised-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_map_side_raised_dir}/Open Annihilation" "${oa_map_side_raised_dir}/data"
        "${oa_map_side_raised_dir}/map-side.conf")
      set_tests_properties(map-side-raised-clean PROPERTIES FIXTURES_SETUP map-side-raised-clean)
      add_test(NAME native-map-side-raised COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mod "${oa_map_side_raised_dir}/mod/oamod.yaml"
        --mod-dir "${oa_map_side_raised_dir}/mod" --skip-intro --mute --check-map-side
        --preferences-file "${oa_map_side_raised_dir}/map-side.conf"
        --user-folder "${oa_map_side_raised_dir}/Open Annihilation"
        --data-dir "${oa_map_side_raised_dir}/data")
      set_tests_properties(native-map-side-raised PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_map_side_raised_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED map-side-raised-clean)
      # One 2,040-cell map, a match, and Whole map, once for each renderer
      # the farm runs headless. The check writes the map into the mod folder,
      # prints the process's peak memory and stores the minimap and far-view
      # digests in the working directory. Each renderer has its own folder.
      # Hardware 2D and Full name the card capable: the software renderer is
      # what the farm has. It draws on four threads, which the check's peak
      # ceilings were measured on: each drawing thread holds memory of its own.
      foreach(oa_largest_renderer software hardware-2d full-3d)
        set(oa_largest_dir
          "${CMAKE_CURRENT_BINARY_DIR}/native-checks/largest-map-${oa_largest_renderer}")
        set(oa_largest_force)
        if(NOT oa_largest_renderer STREQUAL "software")
          set(oa_largest_force --force-capable)
        endif()
        file(MAKE_DIRECTORY "${oa_largest_dir}/mod")
        file(WRITE "${oa_largest_dir}/mod/oamod.yaml"
          "oamod: 1\n"
          "id: wide-map\n"
          "name: t\n"
          "version: \"1\"\n"
          "requires: {base: ta-3.1c, catalogue: 1}\n"
          "author: {name: unknown}\n"
          "packaging: {revision: 1, date: 2026-10-04, packager: t}\n"
          "limits: {map-side: 2040}\n")
        add_test(NAME largest-map-${oa_largest_renderer}-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
          "${oa_largest_dir}/Open Annihilation" "${oa_largest_dir}/data"
          "${oa_largest_dir}/largest-map.conf")
        set_tests_properties(largest-map-${oa_largest_renderer}-clean PROPERTIES
          FIXTURES_SETUP largest-map-${oa_largest_renderer}-clean)
        add_test(NAME native-largest-map-${oa_largest_renderer} COMMAND oa-game
          --game-dir "${OA_GAME_DIR}"
          --mod "${oa_largest_dir}/mod/oamod.yaml"
          --mod-dir "${oa_largest_dir}/mod"
          --skip-intro --mute --check-largest-map --draw-threads 4
          --renderer=${oa_largest_renderer} ${oa_largest_force}
          --resolution 640x480
          --preferences-file "${oa_largest_dir}/largest-map.conf"
          --user-folder "${oa_largest_dir}/Open Annihilation"
          --data-dir "${oa_largest_dir}/data")
        set_tests_properties(native-largest-map-${oa_largest_renderer} PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_largest_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          FIXTURES_REQUIRED largest-map-${oa_largest_renderer}-clean
          FIXTURES_SETUP largest-map-${oa_largest_renderer}-files
          PASS_REGULAR_EXPRESSION "largest map: side 2040"
          FAIL_REGULAR_EXPRESSION "map side check:")
      endforeach()
      # The built-in computer player against itself for 36,000 ticks on the
      # 2,040-cell map the software check writes: both seats build, extract
      # and fight, and the match's world digest is the one stored here, so a
      # change that moves any simulation result on the largest map fails.
      set(oa_largest_brain_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/largest-map-brain")
      set(oa_largest_mod "${CMAKE_CURRENT_BINARY_DIR}/native-checks/largest-map-software/mod")
      file(MAKE_DIRECTORY "${oa_largest_brain_dir}")
      add_test(NAME largest-map-brain-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_largest_brain_dir}/Open Annihilation" "${oa_largest_brain_dir}/data"
        "${oa_largest_brain_dir}/largest-map-brain.conf")
      set_tests_properties(largest-map-brain-clean PROPERTIES
        FIXTURES_SETUP largest-map-brain-clean)
      add_test(NAME native-largest-map-brain-match COMMAND oa-game
        --game-dir "${OA_GAME_DIR}"
        --mod "${oa_largest_mod}/oamod.yaml"
        --mod-dir "${oa_largest_mod}"
        --skip-intro --mute --headless-check
        --brain-match builtin,builtin --brain-map largest
        --seed 4242 --match-ticks 36000
        --preferences-file "${oa_largest_brain_dir}/largest-map-brain.conf"
        --user-folder "${oa_largest_brain_dir}/Open Annihilation"
        --data-dir "${oa_largest_brain_dir}/data")
      set_tests_properties(native-largest-map-brain-match PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_largest_brain_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        FIXTURES_REQUIRED "largest-map-brain-clean;largest-map-software-files"
        PASS_REGULAR_EXPRESSION "brain match: digest 0aeddfee73ec9077")
      # The same check on the original side, with no raised limit, so the
      # cost of 2,040 cells is separate from the engine's fixed cost.
      foreach(oa_base_renderer software hardware-2d full-3d)
        set(oa_base_dir
          "${CMAKE_CURRENT_BINARY_DIR}/native-checks/largest-map-baseline-${oa_base_renderer}")
        set(oa_base_force)
        if(NOT oa_base_renderer STREQUAL "software")
          set(oa_base_force --force-capable)
        endif()
        file(MAKE_DIRECTORY "${oa_base_dir}/mod")
        add_test(NAME largest-map-baseline-${oa_base_renderer}-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
          "${oa_base_dir}/Open Annihilation" "${oa_base_dir}/data"
          "${oa_base_dir}/largest-map.conf")
        set_tests_properties(largest-map-baseline-${oa_base_renderer}-clean PROPERTIES
          FIXTURES_SETUP largest-map-baseline-${oa_base_renderer}-clean)
        add_test(NAME native-largest-map-baseline-${oa_base_renderer} COMMAND oa-game
          --game-dir "${OA_GAME_DIR}"
          --mod-dir "${oa_base_dir}/mod"
          --skip-intro --mute --check-largest-map --draw-threads 4
          --renderer=${oa_base_renderer} ${oa_base_force}
          --resolution 640x480
          --preferences-file "${oa_base_dir}/largest-map.conf"
          --user-folder "${oa_base_dir}/Open Annihilation"
          --data-dir "${oa_base_dir}/data")
        set_tests_properties(native-largest-map-baseline-${oa_base_renderer} PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_base_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          FIXTURES_REQUIRED largest-map-baseline-${oa_base_renderer}-clean
          PASS_REGULAR_EXPRESSION "largest map: side 1280"
          FAIL_REGULAR_EXPRESSION "map side check:")
      endforeach()
      # The welcome setup over the main menu: Deutsch, a language pack that
      # fails and then installs on Retry, Skip setup, both online choices,
      # and Start playing. The pack is served by the check. Each run starts
      # from a clean folder.
      set(oa_first_run_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/first-run")
      file(MAKE_DIRECTORY "${oa_first_run_dir}")
      add_test(NAME first-run-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_first_run_dir}/Open Annihilation" "${oa_first_run_dir}/data"
        "${oa_first_run_dir}/first-run.conf")
      set_tests_properties(first-run-clean PROPERTIES FIXTURES_SETUP first-run-clean)
      add_test(NAME native-first-run COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --first-run --check-first-run
        --preferences-file "${oa_first_run_dir}/first-run.conf"
        --user-folder "${oa_first_run_dir}/Open Annihilation"
        --data-dir "${oa_first_run_dir}/data")
      set_tests_properties(native-first-run PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_first_run_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED first-run-clean)
      # The pre-game window: an empty player folder, Deutsch, the check's
      # install copied into Games and Expansions, then online features on the
      # menu. --game-dir is what the menu plays. Each run starts from a clean
      # folder.
      set(oa_setup_window_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/setup-window")
      file(MAKE_DIRECTORY "${oa_setup_window_dir}")
      add_test(NAME setup-window-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_setup_window_dir}/Open Annihilation" "${oa_setup_window_dir}/data"
        "${oa_setup_window_dir}/setup-window.conf")
      set_tests_properties(setup-window-clean PROPERTIES FIXTURES_SETUP setup-window-clean)
      add_test(NAME native-setup-window COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --first-run --check-setup-window
        --preferences-file "${oa_setup_window_dir}/setup-window.conf"
        --user-folder "${oa_setup_window_dir}/Open Annihilation"
        --data-dir "${oa_setup_window_dir}/data")
      set_tests_properties(native-setup-window PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_setup_window_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED setup-window-clean)
      # A mod folder whose maps folder holds a map's OTA, with a multiplayer
      # schema, and no terrain, under a name that lists first: Total Mayhem
      # ships such settings for downloadable maps a game may not have. With
      # no skirmish map stored, the default passes over it to the first map
      # that can be selected, and the main menu opens.
      set(oa_no_terrain_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-without-terrain")
      file(MAKE_DIRECTORY "${oa_no_terrain_dir}/mod/maps")
      file(WRITE "${oa_no_terrain_dir}/mod/maps/AAA No Terrain.ota"
        "[GlobalHeader]\n{\nmissionname=AAA No Terrain;\nnumplayers=2;\nSCHEMACOUNT=1;\n"
        "[Schema 0]\n{\nType=Network 1;\nSurfaceMetal=3;\n}\n}\n")
      add_test(NAME map-without-terrain-clean COMMAND ${CMAKE_COMMAND} -E rm -f
        "${oa_no_terrain_dir}/map-without-terrain.conf")
      set_tests_properties(map-without-terrain-clean PROPERTIES
        FIXTURES_SETUP map-without-terrain-clean)
      add_test(NAME native-map-without-terrain COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mod-dir "${oa_no_terrain_dir}/mod" --skip-intro --mute --headless-check --frames 1
        --preferences-file "${oa_no_terrain_dir}/map-without-terrain.conf"
        --data-dir "${oa_no_terrain_dir}/data")
      set_tests_properties(native-map-without-terrain PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_no_terrain_dir}"
        FIXTURES_REQUIRED map-without-terrain-clean
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "native check: main menu open"
        FAIL_REGULAR_EXPRESSION "cannot be selected")
      # When the main menu's hum starts, read from the log's order: never
      # while the setup shows or a start movie plays, and always with the
      # main menu once they are over. A start without the setup plays the
      # movies (one frame each), then the menu starts the hum; with
      # --skip-intro the menu starts it at once.
      set(oa_menu_hum_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/menu-hum")
      file(MAKE_DIRECTORY "${oa_menu_hum_dir}")
      add_test(NAME native-menu-hum-start COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --headless-check --frames 1
        --preferences-file "${oa_menu_hum_dir}/start.conf")
      set_tests_properties(native-menu-hum-start PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_menu_hum_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "intro 1\\.[Zz][Rr][Bb]: decoded 1 frame.*intro 2\\.[Zz][Rr][Bb]: decoded 1 frame.*menu hum: starts.*native check: the game offers"
        FAIL_REGULAR_EXPRESSION "menu hum: waits|menu hum: starts.*[Zz][Rr][Bb]: decoded")
      add_test(NAME native-menu-hum-start-skip-intro COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --frames 1
        --preferences-file "${oa_menu_hum_dir}/start-skip-intro.conf")
      set_tests_properties(native-menu-hum-start-skip-intro PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_menu_hum_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "menu hum: starts.*native check: the game offers"
        FAIL_REGULAR_EXPRESSION "menu hum: waits|[Zz][Rr][Bb]: decoded")
      # A first start: the setup window copies the game and the archives are
      # mounted, and the hum still waits while the setup's online step shows
      # over the menu. Then the whole walk over the menu to Start playing,
      # after which the movies play and only then the hum starts; with
      # --skip-intro the hum starts as the walk ends. Each run starts from a
      # clean folder.
      set(oa_menu_hum_cases setup first-run first-run-skip-intro)
      set(oa_menu_hum_scratch)
      foreach(oa_menu_hum_case ${oa_menu_hum_cases})
        set(oa_menu_hum_case_dir "${oa_menu_hum_dir}/${oa_menu_hum_case}")
        file(MAKE_DIRECTORY "${oa_menu_hum_case_dir}")
        list(APPEND oa_menu_hum_scratch "${oa_menu_hum_case_dir}/Open Annihilation"
          "${oa_menu_hum_case_dir}/data" "${oa_menu_hum_case_dir}/menu-hum.conf")
      endforeach()
      add_test(NAME menu-hum-clean COMMAND ${CMAKE_COMMAND} -E rm -rf ${oa_menu_hum_scratch})
      set_tests_properties(menu-hum-clean PROPERTIES FIXTURES_SETUP menu-hum-clean)
      foreach(oa_menu_hum_case ${oa_menu_hum_cases})
        set(oa_menu_hum_case_dir "${oa_menu_hum_dir}/${oa_menu_hum_case}")
        if(oa_menu_hum_case STREQUAL "setup")
          set(oa_menu_hum_switches --check-setup-window)
          set(oa_menu_hum_pass
            "setup window check: the game was copied.*menu hum: waits.*setup window check: passed")
          set(oa_menu_hum_fail "menu hum: starts|[Zz][Rr][Bb]: decoded")
        elseif(oa_menu_hum_case STREQUAL "first-run")
          set(oa_menu_hum_switches --check-first-run)
          set(oa_menu_hum_pass
            "menu hum: waits.*first-run: done.*intro 1\\.[Zz][Rr][Bb]: decoded 1 frame.*intro 2\\.[Zz][Rr][Bb]: decoded 1 frame.*menu hum: starts.*first-run check: passed")
          set(oa_menu_hum_fail "menu hum: starts.*(first-run: done|[Zz][Rr][Bb]: decoded)")
        else()
          set(oa_menu_hum_switches --check-first-run --skip-intro)
          set(oa_menu_hum_pass "menu hum: waits.*first-run: done.*menu hum: starts.*first-run check: passed")
          set(oa_menu_hum_fail "menu hum: starts.*first-run: done|[Zz][Rr][Bb]: decoded")
        endif()
        add_test(NAME native-menu-hum-${oa_menu_hum_case} COMMAND oa-game --game-dir "${OA_GAME_DIR}"
          --mute --frames 1 --first-run ${oa_menu_hum_switches}
          --preferences-file "${oa_menu_hum_case_dir}/menu-hum.conf"
          --user-folder "${oa_menu_hum_case_dir}/Open Annihilation"
          --data-dir "${oa_menu_hum_case_dir}/data")
        set_tests_properties(native-menu-hum-${oa_menu_hum_case} PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_menu_hum_case_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          PASS_REGULAR_EXPRESSION "${oa_menu_hum_pass}"
          FAIL_REGULAR_EXPRESSION "${oa_menu_hum_fail}"
          FIXTURES_REQUIRED menu-hum-clean)
      endforeach()
      # The locator, driven with Tab onto the fixture install and then the
      # choose key. It leaves before a match. Each run starts from a clean
      # folder.
      set(oa_folder_chooser_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/folder-chooser")
      file(MAKE_DIRECTORY "${oa_folder_chooser_dir}")
      add_test(NAME folder-chooser-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_folder_chooser_dir}/Open Annihilation" "${oa_folder_chooser_dir}/data"
        "${oa_folder_chooser_dir}/folder-chooser.conf")
      set_tests_properties(folder-chooser-clean PROPERTIES FIXTURES_SETUP folder-chooser-clean)
      add_test(NAME native-folder-chooser COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-folder-chooser
        --preferences-file "${oa_folder_chooser_dir}/folder-chooser.conf"
        --user-folder "${oa_folder_chooser_dir}/Open Annihilation"
        --data-dir "${oa_folder_chooser_dir}/data")
      set_tests_properties(native-folder-chooser PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_folder_chooser_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED folder-chooser-clean)
      # Made-up mod packages installed through the game: a missing file
      # refused, a package the Finder made installed with no question from a
      # dropped file, an update asked and cancelled then replaced, three
      # revisions keeping one .backup, a reinstall, an older revision
      # declined, another version installed alongside, a folder that holds
      # another mod left as it is, a profile that does not resolve refused,
      # and a kept version that cannot be played refused; ROLL BACK twice in
      # the Library; then, over soft restarts, PLAY NOW, a replace of the
      # mod played and its roll back, each put in place between runs, and a
      # stop mid-replace settled before the mod folder is resolved.
      set(oa_mod_install_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mod-install")
      file(MAKE_DIRECTORY "${oa_mod_install_dir}")
      add_test(NAME native-mod-install COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mod-install
        --install-mod "${oa_mod_install_dir}/missing.oamod"
        --preferences-file "${oa_mod_install_dir}/mod-install.conf"
        --user-folder "${oa_mod_install_dir}/Open Annihilation")
      set_tests_properties(native-mod-install PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mod_install_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The Library over a feed of made-up packages, with no network: the
      # main menu's OA button as before with no update waiting, opening the
      # Library on Mods, its dot and the Library on Updates with two, GET and
      # CANCEL reaching the feed, OPEN FOLDER and HOMEPAGE through the
      # recorded openers, ROLL BACK's question over the Library, PLAY NOW's
      # soft restart, Settings over the Library and the Library over Settings,
      # the shortcut and the in-match OA button opening Settings, at 640x480
      # and 1920x1080. Its data and the player's folder stay in the build tree.
      set(oa_library_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/library")
      file(MAKE_DIRECTORY "${oa_library_dir}")
      add_test(NAME native-library COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-library
        --preferences-file "${oa_library_dir}/library.conf"
        --user-folder "${oa_library_dir}/Open Annihilation"
        --data-dir "${oa_library_dir}/data")
      set_tests_properties(native-library PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The Library's Maps tab and the Active tab's map tiles, with three
      # packs: one installed with a preview picture, one installed with only
      # its terrain minimap, and one listed so its picture comes from the
      # check's registry. Each picture is its own size, and none is the well
      # drawn while a picture is missing.
      set(oa_library_previews_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/library-map-previews")
      file(MAKE_DIRECTORY "${oa_library_previews_dir}")
      add_test(NAME library-map-previews-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_library_previews_dir}/Open Annihilation"
        "${oa_library_previews_dir}/data"
        "${oa_library_previews_dir}/library-map-previews.conf")
      set_tests_properties(library-map-previews-clean PROPERTIES
        FIXTURES_SETUP library-map-previews-clean)
      add_test(NAME native-library-map-previews COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-library-map-previews
        --preferences-file "${oa_library_previews_dir}/library-map-previews.conf"
        --user-folder "${oa_library_previews_dir}/Open Annihilation"
        --data-dir "${oa_library_previews_dir}/data")
      set_tests_properties(native-library-map-previews PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_previews_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED library-map-previews-clean)
      # Core Contingency is turned off and its maps leave the skirmish list
      # when the Library closes. The demo is then chosen, when
      # OA_DEMO_INSTALLER names its installer, and mounted on the next close.
      # --game-dir is the source of the copy; the check plays the player's copy.
      set(oa_library_content_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/library-content")
      file(MAKE_DIRECTORY "${oa_library_content_dir}")
      add_test(NAME library-content-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_library_content_dir}/Open Annihilation"
        "${oa_library_content_dir}/library-content.conf")
      set_tests_properties(library-content-clean PROPERTIES
        FIXTURES_SETUP library-content-clean)
      add_test(NAME native-library-content COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-library-content
        --preferences-file "${oa_library_content_dir}/library-content.conf"
        --user-folder "${oa_library_content_dir}/Open Annihilation")
      set(oa_library_content_env
        "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      if(OA_DEMO_INSTALLER)
        string(APPEND oa_library_content_env ";OA_DEMO_INSTALLER=${OA_DEMO_INSTALLER}")
      endif()
      set_tests_properties(native-library-content PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_content_dir}"
        ENVIRONMENT "${oa_library_content_env}"
        FIXTURES_REQUIRED library-content-clean)
      # Ridge, from an added registry, installed while the Library shows, then
      # an update whose rules change. At 640x480 the row's details page has no
      # tabs. NOT NOW leaves that page. UPDATE, fifty times, leaves the Library
      # on top with its tabs on the next frames, and it is still there once the
      # update is no longer offered. The player's folder stays in the build
      # tree and is cleared before each run, which is when the settings are read.
      set(oa_library_update_question_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/library-update-question")
      file(MAKE_DIRECTORY "${oa_library_update_question_dir}")
      add_test(NAME library-update-question-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_library_update_question_dir}/Open Annihilation"
        "${oa_library_update_question_dir}/files"
        "${oa_library_update_question_dir}/data"
        "${oa_library_update_question_dir}/library-update-question.conf")
      set_tests_properties(library-update-question-clean PROPERTIES
        FIXTURES_SETUP library-update-question-clean)
      add_test(NAME native-library-update-question COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-library-update-question
        --preferences-file "${oa_library_update_question_dir}/library-update-question.conf"
        --user-folder "${oa_library_update_question_dir}/Open Annihilation"
        --data-dir "${oa_library_update_question_dir}/data")
      set_tests_properties(native-library-update-question PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_update_question_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED library-update-question-clean)
      # The Library's Replays section, over made-up replays written from one
      # recorded game: a headless loopback game recorded with --record-game
      # first, then Replays second in the section list with no replay and with
      # some, WATCH and the way back to the same row, Watch from at the tick
      # that Watch left, KEEP read back from the index, each filter, the kind
      # menu, the search and the sort, TURN ON RECORDING, a campaign titled by
      # its mission name, and, where a process can be started, the Reading…
      # chip, no index process after the Library closes, and the indexed
      # replay's result and timeline strip. A Ctrl key the automation endpoint
      # holds marks a second row. The player's folder and the recording stay
      # in the build tree and are cleared before each run.
      set(oa_library_replays_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/library-replays")
      file(MAKE_DIRECTORY "${oa_library_replays_dir}")
      add_test(NAME library-replays-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_library_replays_dir}/Open Annihilation" "${oa_library_replays_dir}/source"
        "${oa_library_replays_dir}/data" "${oa_library_replays_dir}/library-replays-source.oademo"
        "${oa_library_replays_dir}/library-replays-source.oademo.oa-content"
        "${oa_library_replays_dir}/library-replays.conf" "${oa_library_replays_dir}/source.conf")
      set_tests_properties(library-replays-clean PROPERTIES FIXTURES_SETUP library-replays-clean)
      add_test(NAME native-library-replays-source COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --net-loopback-check 300
        --record-game "${oa_library_replays_dir}/library-replays-source.oademo"
        --user-folder "${oa_library_replays_dir}/source"
        --preferences-file "${oa_library_replays_dir}/source.conf")
      set_tests_properties(native-library-replays-source PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_replays_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED library-replays-clean
        FIXTURES_SETUP library-replays-source)
      add_test(NAME native-library-replays COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-library-replays
        --preferences-file "${oa_library_replays_dir}/library-replays.conf"
        --user-folder "${oa_library_replays_dir}/Open Annihilation"
        --data-dir "${oa_library_replays_dir}/data")
      set_tests_properties(native-library-replays PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_replays_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED "library-replays-clean;library-replays-source")
      # The same recorded game walked through the Library as one replay of any
      # length is (--check-library-replay): listed, given its timeline by the
      # Library's index pass, watched to the middle, watched from there to its
      # end with no error, and exported as a .oademo and a .tad; then read by
      # oa-tool replay and the recording dump. Run with --replay naming a
      # replay past 512 MiB, the check reads that one instead.
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        add_test(NAME native-replays-library-walk COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_library_replays.py"
          --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool>
          --dump $<TARGET_FILE:oa-formats-tad-dump> --game-dir "${OA_GAME_DIR}"
          --replay "${oa_library_replays_dir}/library-replays-source.oademo"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replays-library-walk PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          FIXTURES_REQUIRED library-replays-source)
      endif()
      # A replay that needs an older map pack and a mutator. The pack is only
      # in the catalogue's releases list. One press fetches both from a
      # loopback registry and the replay plays; the mutator's selection is
      # gone afterwards. A release neither list holds reads as not in the
      # catalogue, and with the registry stopped the same replay reads as
      # offline. The playback bar reads a downloaded replay with the kept pack
      # it plays, and a .tad whose 0.8 note names a mod plays and is read with
      # that mod. The working folder stays in the build tree and is cleared
      # before each run.
      set(oa_replays_content_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/replays-content")
      file(MAKE_DIRECTORY "${oa_replays_content_dir}")
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        add_test(NAME replays-content-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
          "${oa_replays_content_dir}/record" "${oa_replays_content_dir}/prepare"
          "${oa_replays_content_dir}/play" "${oa_replays_content_dir}/offline"
          "${oa_replays_content_dir}/serve" "${oa_replays_content_dir}/pictures"
          "${oa_replays_content_dir}/replays-content.facts"
          "${oa_replays_content_dir}/replays-content-source.oademo"
          "${oa_replays_content_dir}/ridge-reach.oamap"
          "${oa_replays_content_dir}/ridge-reach-new.oamap"
          "${oa_replays_content_dir}/ridge-wind.oamut"
          "${oa_replays_content_dir}/ridge-28.oamod" "${oa_replays_content_dir}/ridge-29.oamod"
          "${oa_replays_content_dir}/ridge-gone.oamap" "${oa_replays_content_dir}/ridge-mod"
          "${oa_replays_content_dir}/replays-content-ridge.oademo"
          "${oa_replays_content_dir}/ridge-record" "${oa_replays_content_dir}/expansion"
          "${oa_replays_content_dir}/ridge.key" "${oa_replays_content_dir}/pass.txt"
          "${oa_replays_content_dir}/local")
        set_tests_properties(replays-content-clean PROPERTIES
          FIXTURES_SETUP replays-content-clean)
        add_test(NAME native-replays-content COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replays_content.py"
          --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}" --work-dir "${oa_replays_content_dir}")
        set_tests_properties(native-replays-content PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_replays_content_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          FIXTURES_REQUIRED replays-content-clean)
        # A graphics pack from a registry on this machine, in the Library: found,
        # installed by GET, turned off, updated and still off, and removed.
        add_test(NAME native-library-registry COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_library_registry.py"
          --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}")
        set_tests_properties(native-library-registry PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A registry that asks for the check that the player is a person, and
        # is itself the one that says it was passed: the window over the
        # skirmish's, the campaign's and a battle room's mutators, the map
        # browser, the Library and a demo in it, each a game of its own at once.
        add_test(NAME native-person-check COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_person_check.py"
          --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}")
        set_tests_properties(native-person-check PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} PROCESSORS 6)
        # Core Prime's replay list, from a loopback feed and key server. The
        # list fills and the next page follows, a planet narrows it, a download
        # asks for an oademo key and writes the file, Watch plays it, a release
        # that changed is read again, a file whose digest differs is refused,
        # and with the server stopped the list reads offline. The working
        # folder stays in the build tree and is cleared before each run.
        set(oa_replays_core_prime_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/replays-core-prime")
        file(MAKE_DIRECTORY "${oa_replays_core_prime_dir}")
        add_test(NAME replays-core-prime-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
          "${oa_replays_core_prime_dir}/record" "${oa_replays_core_prime_dir}/play"
          "${oa_replays_core_prime_dir}/offline" "${oa_replays_core_prime_dir}/pictures"
          "${oa_replays_core_prime_dir}/backoff" "${oa_replays_core_prime_dir}/rate"
          "${oa_replays_core_prime_dir}/challenge" "${oa_replays_core_prime_dir}/wait"
          "${oa_replays_core_prime_dir}/prepare" "${oa_replays_core_prime_dir}/ridge-record"
          "${oa_replays_core_prime_dir}/beside" "${oa_replays_core_prime_dir}/serve"
          "${oa_replays_core_prime_dir}/core-prime.facts"
          "${oa_replays_core_prime_dir}/replays-content.facts"
          "${oa_replays_core_prime_dir}/core-prime-source.oademo"
          "${oa_replays_core_prime_dir}/core-prime-ridge.oademo"
          "${oa_replays_core_prime_dir}/listed-battle.oademo"
          "${oa_replays_core_prime_dir}/ridge-reach.oamap"
          "${oa_replays_core_prime_dir}/ridge-reach-new.oamap"
          "${oa_replays_core_prime_dir}/ridge-wind.oamut"
          "${oa_replays_core_prime_dir}/ridge-28.oamod" "${oa_replays_core_prime_dir}/ridge-29.oamod"
          "${oa_replays_core_prime_dir}/ridge-gone.oamap" "${oa_replays_core_prime_dir}/ridge-mod"
          "${oa_replays_core_prime_dir}/ridge.key" "${oa_replays_core_prime_dir}/pass.txt")
        set_tests_properties(replays-core-prime-clean PROPERTIES
          FIXTURES_SETUP replays-core-prime-clean)
        add_test(NAME native-replays-core-prime COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replays_core_prime.py"
          --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}" --work-dir "${oa_replays_core_prime_dir}")
        set_tests_properties(native-replays-core-prime PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_replays_core_prime_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
          FIXTURES_REQUIRED replays-core-prime-clean)
      endif()
      # Made-up mod packages posted as the download queue posts them, from a
      # built-in registry and two added ones, installed while the Library
      # shows: the built-in one's with no question, the added ones' asking
      # REPLACE MOD and FOLDER IN USE over the Library, refusals in its
      # queue, a file still asking UPDATE MOD, ROLL BACK's question and PLAY
      # NOW from the Library; then, over soft restarts, an update to the mod
      # played held until the mod is switched; and last a run nobody
      # watches, the check's prompts off on the dummy video driver, where a
      # chosen mod installs and asks only while the Library shows and a file
      # waits. Its data, settings and the player's folder stay in the build
      # tree, and are cleared before each run, which is when the settings
      # are read.
      set(oa_library_install_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/library-install")
      file(MAKE_DIRECTORY "${oa_library_install_dir}")
      add_test(NAME library-install-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_library_install_dir}/Open Annihilation" "${oa_library_install_dir}/files"
        "${oa_library_install_dir}/data" "${oa_library_install_dir}/library-install.conf")
      set_tests_properties(library-install-clean PROPERTIES FIXTURES_SETUP library-install-clean)
      add_test(NAME native-library-install COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-library-install
        --preferences-file "${oa_library_install_dir}/library-install.conf"
        --user-folder "${oa_library_install_dir}/Open Annihilation"
        --data-dir "${oa_library_install_dir}/data")
      set_tests_properties(native-library-install PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_library_install_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED library-install-clean)
      # The pseudo language pack installed through the game: a dropped file
      # asked and installed, the same package declined, then a catalogue
      # revision installed while Settings stay open and no prompt shows.
      # The pack's sources sit beside the player's folder, never in Languages
      # until the check installs them.
      set(oa_language_install_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-install")
      file(MAKE_DIRECTORY "${oa_language_install_dir}")
      file(WRITE "${oa_language_install_dir}/language-install.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"en-XA\"\n")
      add_test(NAME language-install-pack COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/src/data/languages/tests/pseudo-pack"
        "${oa_language_install_dir}/pseudo-pack")
      set_tests_properties(language-install-pack PROPERTIES FIXTURES_SETUP language-install-pack)
      # A previous run's pack would already be shown. Clear it before the
      # process starts, which is when packs are read.
      add_test(NAME language-install-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_language_install_dir}/Open Annihilation/Languages")
      set_tests_properties(language-install-clean PROPERTIES FIXTURES_SETUP language-install-clean)
      add_test(NAME native-language-install COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-language-install
        --preferences-file "${oa_language_install_dir}/language-install.conf"
        --user-folder "${oa_language_install_dir}/Open Annihilation")
      set_tests_properties(native-language-install PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_language_install_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED "language-install-pack;language-install-clean")
      # A folder without a profile whose second side lacks its LOGO: the
      # Library's PLAY NOW refuses it. A folder without a profile, and a
      # profile, whose second side's intgaf and font name files no folder
      # holds: the Library's PLAY NOW switches to each, the main menu warns
      # once of both files
      # and that its games still start, and a skirmish on that side starts
      # and plays. A mod folder whose unit files are missing: the main menu
      # warns once that its games cannot start, and Skirmish's Start warns
      # again and stays on the setup; a profile whose commander's file the
      # unit catalog drops, and whose second side's intgaf names a GAF no
      # folder holds, warns of that commander and that GAF alone; a profile
      # that plays whole warns of nothing and starts its skirmish.
      set(oa_mod_warning_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mod-warning")
      file(MAKE_DIRECTORY "${oa_mod_warning_dir}")
      # Each run starts with no mod chosen: a run that stopped part way
      # leaves its folders and the mod it last chose.
      add_test(NAME mod-warning-clean COMMAND ${CMAKE_COMMAND} -E rm -rf
        "${oa_mod_warning_dir}/Open Annihilation" "${oa_mod_warning_dir}/mod-warning.conf")
      set_tests_properties(mod-warning-clean PROPERTIES FIXTURES_SETUP mod-warning-clean)
      add_test(NAME native-mod-warning COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mod-warning
        --preferences-file "${oa_mod_warning_dir}/mod-warning.conf"
        --user-folder "${oa_mod_warning_dir}/Open Annihilation")
      set_tests_properties(native-mod-warning PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        FIXTURES_REQUIRED mod-warning-clean
        WORKING_DIRECTORY "${oa_mod_warning_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A made-up download check over the main menu: the code, OPEN THE CHECK
      # recording the page, the window closing once the download goes on, TRY
      # AGAIN, CANCEL of that registry's waiting downloads, and nothing shown
      # while a skirmish runs.
      set(oa_challenge_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/challenge")
      file(MAKE_DIRECTORY "${oa_challenge_dir}")
      add_test(NAME native-challenge COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-challenge
        --preferences-file "${oa_challenge_dir}/challenge.conf"
        --user-folder "${oa_challenge_dir}/Open Annihilation")
      set_tests_properties(native-challenge PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_challenge_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The Library's Registries tab, opened from Downloads' link, over a
      # registry list the check writes under its player's folder: one added
      # registry switched off and on at once and removed at once, CLOSE
      # leaving the list as the switch wrote it, an https address refused
      # without a check, and an .oareg file whose catalogue at 127.0.0.1:1
      # cannot be reached. The data folder is the check's own.
      set(oa_registries_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/registries")
      file(MAKE_DIRECTORY "${oa_registries_dir}")
      add_test(NAME native-registries COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-registries
        --preferences-file "${oa_registries_dir}/registries.conf"
        --user-folder "${oa_registries_dir}/Open Annihilation"
        --data-dir "${oa_registries_dir}/data")
      set_tests_properties(native-registries PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_registries_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Each renderer failure the game handles while it runs, forced on the
      # renderer the walk of SDL's render drivers makes, which on the dummy
      # video driver is SDL's software renderer: the walk itself, a present
      # that fails in a match and on a loading frame, a device reset in a
      # match and during a load, a lost device, a device that waits for its
      # reset, present stalls, a changed floating-point setting, and layers
      # beyond a texture limit of 2048 in tiles. SDL_RENDER_DRIVER is left
      # unset so that the walk runs. native-renderer-ladder-create forces
      # every driver but software to refuse at start.
      set(oa_renderer_ladder_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/renderer-ladder")
      file(MAKE_DIRECTORY "${oa_renderer_ladder_dir}")
      add_test(NAME native-renderer-ladder COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-renderer-ladder
        --snapshot "${oa_renderer_ladder_dir}/renderer-ladder.ppm"
        --preferences-file "${oa_renderer_ladder_dir}/renderer-ladder.conf")
      add_test(NAME native-renderer-ladder-create COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-renderer-ladder --render-fault create
        --preferences-file "${oa_renderer_ladder_dir}/renderer-ladder-create.conf")
      set_tests_properties(native-renderer-ladder native-renderer-ladder-create PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_renderer_ladder_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        ENVIRONMENT_MODIFICATION "SDL_RENDER_DRIVER=unset:;SDL_FRAMEBUFFER_ACCELERATION=unset:")
      # Legacy 3D's two flags, --legacy-3d and --renderer=legacy-3d, still
      # start the game now that Legacy 3D is no longer a renderer: each start
      # says on the terminal that it runs as Full 3D, and plays on to the
      # main menu.
      add_test(NAME native-legacy-3d-flag COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --frames 1 --legacy-3d
        --preferences-file "${oa_renderer_ladder_dir}/legacy-3d-flag.conf")
      add_test(NAME native-legacy-3d-renderer-flag COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --headless-check --frames 1 --renderer=legacy-3d
        --preferences-file "${oa_renderer_ladder_dir}/legacy-3d-renderer-flag.conf")
      set_tests_properties(native-legacy-3d-flag native-legacy-3d-renderer-flag PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_renderer_ladder_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "--legacy-3d and --renderer=legacy-3d now run as Full 3D \\(--renderer=full-3d\\): Legacy 3D is no longer a renderer.*native check: the game offers"
        FAIL_REGULAR_EXPRESSION "open-annihilation: --renderer takes|Legacy 3D in use")
      # The memory guard's case of the accelerated tier, which the check
      # switches on over the same renderer as --hardware-acceleration and
      # --force-capable would: through the check's own sample of the
      # system's memory, the guard refuses the tier's buffers, then drops it
      # for the run. The same for the Full tier, switched on as
      # --hardware-acceleration=full would: the guard refuses Full's pages
      # and drops Full before Basic. Each skips under 2 GiB.
      add_test(NAME native-renderer-ladder-memory COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-renderer-ladder --render-fault memory
        --preferences-file "${oa_renderer_ladder_dir}/renderer-ladder-memory.conf")
      add_test(NAME native-renderer-ladder-full-memory COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-renderer-ladder --render-fault full-memory
        --preferences-file "${oa_renderer_ladder_dir}/renderer-ladder-full-memory.conf")
      set_tests_properties(native-renderer-ladder-memory native-renderer-ladder-full-memory
        PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_renderer_ladder_dir}"
        SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        ENVIRONMENT_MODIFICATION "SDL_RENDER_DRIVER=unset:;SDL_FRAMEBUFFER_ACCELERATION=unset:")
      # The first mission's briefing opened from NEWGAME.GUI with sound on the
      # dummy device: its narration is heard exactly while SHUTUP is on,
      # SHUTUP silences it, plays it anew and turns off once it is over,
      # PrevMenu, Start and their keys Escape and Enter silence it, and every
      # briefing opens with SHUTUP on.
      set(oa_briefing_narration_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/briefing-narration")
      file(MAKE_DIRECTORY "${oa_briefing_narration_dir}")
      add_test(NAME native-briefing-narration COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --check-briefing-narration
        --snapshot "${oa_briefing_narration_dir}/briefing-narration.ppm"
        --preferences-file "${oa_briefing_narration_dir}/briefing-narration.conf")
      set_tests_properties(native-briefing-narration PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_briefing_narration_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # F4 in a skirmish slides the kills board in at the battlefield's top
      # right through the SDL presenter, with no dialog, and away again.
      # The key below Escape, typing '\' as on an Italian layout, turns the
      # damage bars on and off. Space selects nothing and moves no camera;
      # held, it slides the board
      # in and raises the status strip over the battlefield's bottom left,
      # every frame leaving the bottom bar as it was. The console's clock
      # hides while Space is held and the strip and the board close, then
      # fades back in.
      set(oa_kill_board_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/kill-board")
      file(MAKE_DIRECTORY "${oa_kill_board_check_dir}")
      add_test(NAME native-kill-board COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-kill-board
        --preferences-file "${oa_kill_board_check_dir}/kill-board.conf")
      set_tests_properties(native-kill-board PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_kill_board_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same in the Full tier, on SDL's software renderer taken as capable:
      # the board's foreground painted on the overlay canvas and its shading
      # a black quad the card blends under it at the shade level's alpha.
      set(oa_kill_board_full_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/kill-board-full")
      file(MAKE_DIRECTORY "${oa_kill_board_full_check_dir}")
      add_test(NAME native-kill-board-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-kill-board --hardware-acceleration=full --force-capable
        --preferences-file "${oa_kill_board_full_check_dir}/kill-board.conf")
      set_tests_properties(native-kill-board-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_kill_board_full_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The headless skirmish's first ticks played in director mode, drawn,
      # reach the world the same ticks replayed there undrawn reach; director
      # frames show the battlefield alone, move by half a map pixel and zoom
      # past the player's range, and the fight's sounds reach the director's
      # hooks.
      set(oa_director_view_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/director-view")
      file(MAKE_DIRECTORY "${oa_director_view_dir}")
      add_test(NAME native-director-view COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-director-view
        --snapshot "${oa_director_view_dir}/director-view.ppm"
        --preferences-file "${oa_director_view_dir}/director-view.conf")
      set_tests_properties(native-director-view PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_director_view_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
      # Photo mode in a window on the dummy drivers: the battlefield alone,
      # the view put back on leaving, and no order or click changing the match.
      set(oa_photo_mode_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-mode")
      file(MAKE_DIRECTORY "${oa_photo_mode_dir}/user")
      add_test(NAME native-photo-mode COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo mode
        --user-folder "${oa_photo_mode_dir}/user"
        --preferences-file "${oa_photo_mode_dir}/photo-mode.conf")
      set_tests_properties(native-photo-mode PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_mode_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Photo commands on their keys: F9, Space, the shutter, Enter, Primary+C,
      # PageUp, a refused turn, and Take photo moved to K. Ctrl+F9 is a
      # screenshot outside photo mode and a photo inside it.
      set(oa_photo_keys_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-keys")
      file(MAKE_DIRECTORY "${oa_photo_keys_dir}/user")
      add_test(NAME native-photo-keys COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo keys
        --user-folder "${oa_photo_keys_dir}/user"
        --preferences-file "${oa_photo_keys_dir}/photo-keys.conf")
      set_tests_properties(native-photo-keys PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_keys_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo keys: ok"
        FAIL_REGULAR_EXPRESSION "photo keys failed:")
      # The photo panel: every control, hide and show, guides that stay out of
      # the photo, a square crop, a pan that never selects, and the preferences
      # file put back. The snapshot is the window after the check.
      set(oa_photo_panel_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-panel")
      file(MAKE_DIRECTORY "${oa_photo_panel_dir}/user")
      add_test(NAME native-photo-panel COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo panel
        --snapshot "${oa_photo_panel_dir}/photo-panel.ppm"
        --user-folder "${oa_photo_panel_dir}/user"
        --preferences-file "${oa_photo_panel_dir}/photo-panel.conf")
      set_tests_properties(native-photo-panel PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_panel_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo panel: ok"
        FAIL_REGULAR_EXPRESSION "photo panel failed:")
      # A controller and a phone open photo mode, frame the shot and take it.
      # 852x393 is the phone layout, so MENU's Photo mode is there to press.
      set(oa_photo_pad_touch_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-pad-touch")
      file(MAKE_DIRECTORY "${oa_photo_pad_touch_dir}/user")
      add_test(NAME native-photo-pad-touch COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo pad-touch --resolution 852x393
        --user-folder "${oa_photo_pad_touch_dir}/user"
        --preferences-file "${oa_photo_pad_touch_dir}/photo-pad-touch.conf")
      set_tests_properties(native-photo-pad-touch PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_pad_touch_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1"
        PASS_REGULAR_EXPRESSION "photo pad-touch: ok"
        FAIL_REGULAR_EXPRESSION "photo pad-touch failed:")
      # A request to close the window while photo mode is open asks over it,
      # in the frame and the automation tree, and not in a photo. No and
      # Escape go back to photo mode as it was; Yes leaves and ends the run.
      set(oa_photo_close_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-close")
      file(MAKE_DIRECTORY "${oa_photo_close_dir}/user")
      add_test(NAME native-photo-close COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo close
        --user-folder "${oa_photo_close_dir}/user"
        --preferences-file "${oa_photo_close_dir}/photo-close.conf")
      set_tests_properties(native-photo-close PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_close_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo close: ok"
        FAIL_REGULAR_EXPRESSION "photo close failed:")
      # A photo from fixture recording 720: seek, step, the file name and
      # digest in the PNG, then the pinned end. OA_REPLAY_FIXTURES names the
      # folder that holds the fixture recordings, from the environment
      # variable of that name or -DOA_REPLAY_FIXTURES=PATH; a build tree keeps
      # the value it was configured with. Without that recording in it the
      # check is reported skipped.
      set(OA_REPLAY_FIXTURES "$ENV{OA_REPLAY_FIXTURES}" CACHE PATH
        "Folder of the fixture recordings that native-photo-replay plays")
      if(OA_REPLAY_FIXTURES STREQUAL "" AND NOT "$ENV{OA_REPLAY_FIXTURES}" STREQUAL "")
        set_property(CACHE OA_REPLAY_FIXTURES PROPERTY VALUE "$ENV{OA_REPLAY_FIXTURES}")
      endif()
      set(oa_photo_replay_name "720 - Show Down - NJ_THUG, Screamer.tad")
      set(oa_photo_replay_fixture "${OA_REPLAY_FIXTURES}/${oa_photo_replay_name}")
      set(oa_photo_replay_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-replay")
      file(MAKE_DIRECTORY "${oa_photo_replay_dir}/user")
      # Without the recording the game is started with no --play-demo, and the
      # check reports itself skipped.
      set(oa_photo_replay_demo "")
      if(IS_ABSOLUTE "${OA_REPLAY_FIXTURES}" AND EXISTS "${oa_photo_replay_fixture}")
        set(oa_photo_replay_demo --play-demo "${oa_photo_replay_fixture}")
      endif()
      add_test(NAME native-photo-replay COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo replay ${oa_photo_replay_demo}
        --user-folder "${oa_photo_replay_dir}/user"
        --preferences-file "${oa_photo_replay_dir}/photo-replay.conf")
      set_tests_properties(native-photo-replay PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_replay_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo replay: ok"
        SKIP_REGULAR_EXPRESSION "photo replay: skipped"
        FAIL_REGULAR_EXPRESSION "photo replay failed:")
      # The same replay with Full asked for. The photo is drawn by Full.
      # Without the fixture recording the check reports itself skipped.
      set(oa_photo_replay_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-replay-full")
      file(MAKE_DIRECTORY "${oa_photo_replay_full_dir}/user")
      add_test(NAME native-photo-replay-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo replay --hardware-acceleration=full --force-capable
        ${oa_photo_replay_demo}
        --user-folder "${oa_photo_replay_full_dir}/user"
        --preferences-file "${oa_photo_replay_full_dir}/photo-replay.conf")
      set_tests_properties(native-photo-replay-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_replay_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo replay: full"
        SKIP_REGULAR_EXPRESSION "photo replay: skipped"
        FAIL_REGULAR_EXPRESSION "photo replay failed:")
      # Photo mode's time: freeze, step, the eighths between ticks and slow
      # play, then a shared match and a watcher holding the picture.
      set(oa_photo_time_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-time")
      file(MAKE_DIRECTORY "${oa_photo_time_dir}")
      add_test(NAME native-photo-time COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo time
        --preferences-file "${oa_photo_time_dir}/photo-time.conf")
      set_tests_properties(native-photo-time PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_time_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Photo mode's camera on the processor: the whole map and eight times,
      # each drawn at the battlefield's size with units as models unless a
      # forced budget refuses them, a pan to the view's limits, follow, and
      # the same world after leaving as a pass that never entered.
      set(oa_photo_camera_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-camera")
      file(MAKE_DIRECTORY "${oa_photo_camera_dir}")
      add_test(NAME native-photo-camera COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo camera
        --preferences-file "${oa_photo_camera_dir}/photo-camera.conf")
      set_tests_properties(native-photo-camera PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_camera_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same on Full, on SDL's software renderer taken as capable: every
      # zoom offered is drawn by Full, and a zoom Full cannot draw is not
      # offered.
      set(oa_photo_camera_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-camera-full")
      file(MAKE_DIRECTORY "${oa_photo_camera_full_dir}")
      add_test(NAME native-photo-camera-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo camera --hardware-acceleration=full --force-capable
        --preferences-file "${oa_photo_camera_full_dir}/photo-camera.conf")
      set_tests_properties(native-photo-camera-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_camera_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A photo of the same fight, Off, on the dummy drivers: the PNG is the
      # battlefield with the player's gamma, pinned below, a second photo in
      # that second is named with " 2", and one taken with the played profile
      # id ridge lands in Screenshots/ridge.
      set(oa_photo_capture_sha256 "41d2d9de4aaae6c6360bb7618a7374032ec19c476ae5bee392140b107da6631f")
      set(oa_photo_capture_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-capture")
      file(MAKE_DIRECTORY "${oa_photo_capture_dir}/user")
      add_test(NAME native-photo-capture COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo capture
        --user-folder "${oa_photo_capture_dir}/user"
        --preferences-file "${oa_photo_capture_dir}/photo-capture.conf")
      set_tests_properties(native-photo-capture PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_capture_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo capture: ${oa_photo_capture_sha256}"
        FAIL_REGULAR_EXPRESSION "photo capture check:")
      # Basic saves the battlefield the screen shows, below zoom 1 as well.
      set(oa_photo_capture_basic_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-capture-basic")
      file(MAKE_DIRECTORY "${oa_photo_capture_basic_dir}/user")
      add_test(NAME native-photo-capture-basic COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo capture
        --hardware-acceleration=basic --force-capable
        --user-folder "${oa_photo_capture_basic_dir}/user"
        --preferences-file "${oa_photo_capture_basic_dir}/photo-capture.conf")
      set_tests_properties(native-photo-capture-basic PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_capture_basic_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo capture basic: equal"
        FAIL_REGULAR_EXPRESSION "photo capture check:")
      # The same photo read back from the Full tier before the photo line.
      set(oa_photo_capture_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-capture-full")
      file(MAKE_DIRECTORY "${oa_photo_capture_full_dir}/user")
      add_test(NAME native-photo-capture-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo capture
        --hardware-acceleration=full --force-capable
        --user-folder "${oa_photo_capture_full_dir}/user"
        --preferences-file "${oa_photo_capture_full_dir}/photo-capture.conf")
      set_tests_properties(native-photo-capture-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_capture_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo capture full: drawn"
        FAIL_REGULAR_EXPRESSION "photo capture check:")
      # Each colour grade on the capture check's fight, then that fight with
      # no look. The Off photo's digest is the capture check's. Full filters
      # the preview and the photo of the same frame and does not pin pixels.
      set(oa_photo_looks_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-looks")
      file(MAKE_DIRECTORY "${oa_photo_looks_dir}/user")
      add_test(NAME native-photo-looks COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo looks
        --user-folder "${oa_photo_looks_dir}/user"
        --preferences-file "${oa_photo_looks_dir}/photo-looks.conf")
      set_tests_properties(native-photo-looks PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_looks_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo looks: ok"
        FAIL_REGULAR_EXPRESSION "photo looks check:")
      set(oa_photo_looks_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-looks-full")
      file(MAKE_DIRECTORY "${oa_photo_looks_full_dir}/user")
      add_test(NAME native-photo-looks-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo looks
        --hardware-acceleration=full --force-capable
        --user-folder "${oa_photo_looks_full_dir}/user"
        --preferences-file "${oa_photo_looks_full_dir}/photo-looks.conf")
      set_tests_properties(native-photo-looks-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_looks_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo looks full: ok"
        FAIL_REGULAR_EXPRESSION "photo looks check:")
      # A photo of the turned view on the system video driver. No device skips.
      set(oa_photo_capture_live_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-capture-live")
      file(MAKE_DIRECTORY "${oa_photo_capture_live_dir}/user")
      add_test(NAME native-photo-capture-live COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo live --hardware-acceleration=full
        --user-folder "${oa_photo_capture_live_dir}/user"
        --preferences-file "${oa_photo_capture_live_dir}/photo-capture.conf")
      set_tests_properties(native-photo-capture-live PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_capture_live_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "photo capture live: equal"
        FAIL_REGULAR_EXPRESSION "photo capture check:")
      # One frozen turned frame with depth of field, with haze, and twice with
      # both off. No device, or a card that keeps no depth, skips.
      set(oa_photo_depth_live_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-depth-live")
      file(MAKE_DIRECTORY "${oa_photo_depth_live_dir}/user")
      add_test(NAME native-photo-depth-live COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo depth-live --hardware-acceleration=full
        --user-folder "${oa_photo_depth_live_dir}/user"
        --preferences-file "${oa_photo_depth_live_dir}/photo-depth.conf")
      set_tests_properties(native-photo-depth-live PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_depth_live_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "photo depth live: ok"
        FAIL_REGULAR_EXPRESSION "photo depth live check:")
      # Screen, a 2× and a 4× photo on the processor. Smooth edges is locked.
      # The digests are the first green run's printed line.
      set(oa_photo_sizes_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-sizes")
      file(MAKE_DIRECTORY "${oa_photo_sizes_dir}/user")
      add_test(NAME native-photo-sizes COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo sizes
        --user-folder "${oa_photo_sizes_dir}/user"
        --preferences-file "${oa_photo_sizes_dir}/photo-sizes.conf")
      set_tests_properties(native-photo-sizes PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_sizes_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo sizes pinned: 41d2d9de4aaae6c6360bb7618a7374032ec19c476ae5bee392140b107da6631f 28ae1a5892e874ce1a9749fbb78ce116ed40f9bb14808e7f40be469f157059fb 8b0fe50a79d3e38a5c5c8ab8bcb9d58e6cc5f2032e180a57919eee7df4f129fe"
        FAIL_REGULAR_EXPRESSION "photo sizes failed:")
      # A 2× photo drawn by Full on SDL's software renderer. At the 2× world
      # target's edge, 4× is offered in tiles; a tighter edge leaves it
      # unoffered. The picture is not pinned.
      set(oa_photo_sizes_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-sizes-full")
      file(MAKE_DIRECTORY "${oa_photo_sizes_full_dir}/user")
      add_test(NAME native-photo-sizes-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo sizes
        --hardware-acceleration=full --force-capable
        --user-folder "${oa_photo_sizes_full_dir}/user"
        --preferences-file "${oa_photo_sizes_full_dir}/photo-sizes.conf")
      set_tests_properties(native-photo-sizes-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_sizes_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo sizes full: ok"
        FAIL_REGULAR_EXPRESSION "photo sizes failed:")
      # A poster two views wide at 1:1 equals two photos of that frozen tick
      # placed side by side. The processor draws it. The picture is not pinned.
      set(oa_photo_poster_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-poster")
      file(MAKE_DIRECTORY "${oa_photo_poster_dir}/user")
      add_test(NAME native-photo-poster COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo poster
        --user-folder "${oa_photo_poster_dir}/user"
        --preferences-file "${oa_photo_poster_dir}/photo-poster.conf")
      set_tests_properties(native-photo-poster PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_poster_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo poster: equal"
        FAIL_REGULAR_EXPRESSION "photo poster failed:")
      # The same poster drawn by Full in tiles, on SDL's software renderer.
      # Held to the two photos within the tile bound. The picture is not pinned.
      set(oa_photo_poster_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-poster-full")
      file(MAKE_DIRECTORY "${oa_photo_poster_full_dir}/user")
      add_test(NAME native-photo-poster-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo poster
        --hardware-acceleration=full --force-capable
        --user-folder "${oa_photo_poster_full_dir}/user"
        --preferences-file "${oa_photo_poster_full_dir}/photo-poster.conf")
      set_tests_properties(native-photo-poster-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_poster_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo poster full: ok"
        FAIL_REGULAR_EXPRESSION "photo poster failed:")
      # One frozen Full frame drawn whole and again in tiles. The pictures
      # match within 0.01% of their pixels, with no seam along a tile edge,
      # and within 0.5% at a photo zoom below 1 on SDL's software renderer.
      set(oa_photo_tiles_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-tiles-full")
      file(MAKE_DIRECTORY "${oa_photo_tiles_full_dir}/user")
      add_test(NAME native-photo-tiles-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo tiles
        --hardware-acceleration=full --force-capable
        --user-folder "${oa_photo_tiles_full_dir}/user"
        --preferences-file "${oa_photo_tiles_full_dir}/photo-tiles.conf")
      set_tests_properties(native-photo-tiles-full PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_tiles_full_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "photo tiles full: ok"
        FAIL_REGULAR_EXPRESSION "photo tiles failed:")
      # The same check on the system's own video driver, without
      # --force-capable. It needs a graphics card to draw Full and skips
      # where none does, under the dummy driver included, as the live checks
      # do. A card holds every case, below zoom 1 too, to 0.01%.
      set(oa_photo_tiles_gpu_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-tiles-full-gpu")
      file(MAKE_DIRECTORY "${oa_photo_tiles_gpu_dir}/user")
      add_test(NAME native-photo-tiles-full-gpu COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo tiles --hardware-acceleration=full
        --user-folder "${oa_photo_tiles_gpu_dir}/user"
        --preferences-file "${oa_photo_tiles_gpu_dir}/photo-tiles.conf")
      set_tests_properties(native-photo-tiles-full-gpu PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_tiles_gpu_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "photo tiles full: ok"
        FAIL_REGULAR_EXPRESSION "photo tiles failed:")
      # A turned-view photo drawn whole and again in tiles, on the system's
      # video driver. No device skips. A 4096 photo must match four tiles of
      # 2048 with no differing pixel on a tile edge.
      set(oa_photo_tiles_live_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-tiles-live")
      file(MAKE_DIRECTORY "${oa_photo_tiles_live_dir}/user")
      add_test(NAME native-photo-tiles-live COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo tiles-live --hardware-acceleration=full
        --user-folder "${oa_photo_tiles_live_dir}/user"
        --preferences-file "${oa_photo_tiles_live_dir}/photo-tiles-live.conf")
      set_tests_properties(native-photo-tiles-live PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_tiles_live_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "photo tiles live: ok"
        FAIL_REGULAR_EXPRESSION "photo tiles failed:")
      # The turned view at Enhanced anti-aliasing 4×, on the system video
      # driver. No device skips.
      set(oa_photo_sizes_live_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/photo-sizes-live")
      file(MAKE_DIRECTORY "${oa_photo_sizes_live_dir}/user")
      add_test(NAME native-photo-sizes-live COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-photo sizes --hardware-acceleration=full
        --user-folder "${oa_photo_sizes_live_dir}/user"
        --preferences-file "${oa_photo_sizes_live_dir}/photo-sizes.conf")
      set_tests_properties(native-photo-sizes-live PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_photo_sizes_live_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "photo sizes live: ok"
        FAIL_REGULAR_EXPRESSION "photo sizes failed:")
      # A small director script rendered over the headless skirmish with
      # encoding off, whole and its second chunk alone: every chunk's frames,
      # sound and manifests are written, neither a chunk's sound nor the
      # world depends on the chunks drawn before it, and the render reaches
      # the world the generator's undrawn replay reaches. The frames and the
      # sound are pinned; at 60 frames a second every other frame lies half
      # way between two ticks, and is drawn so, frames zoomed out draw
      # their shadows lighter, and explosions flash as Explosion flash's
      # default, Full, draws them.
      set(oa_director_render_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/director-render")
      set(oa_director_render_sound "1472fefbf92e2976272b8caa626c458118d9767b2e7919384723683d92a9fd8f")
      set(oa_director_render_hashes
        "director render: frames ad37f32e68f3ac1e07753e5680507860a25abe7e0311f55900c90c2561c986a0 sound ${oa_director_render_sound}")
      file(MAKE_DIRECTORY "${oa_director_render_dir}")
      # Preserve the original frame reference independently of optional effects.
      # Their enabled rendering and simulation invariance have separate checks.
      set(oa_director_reference_preferences "open-annihilation-preferences 1\n\"open-annihilation.weapon-lighting\" \"0\"\n\"open-annihilation.nanolathe-lighting\" \"0\"\n\"open-annihilation.wreck-glow\" \"0\"\n\"open-annihilation.heat-distortion\" \"0\"\n")
      file(WRITE "${oa_director_render_dir}/director-render.conf" "${oa_director_reference_preferences}")
      add_test(NAME native-director-render COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-director-render
        --preferences-file "${oa_director_render_dir}/director-render.conf")
      set_tests_properties(native-director-render PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_director_render_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "${oa_director_render_hashes}"
        FAIL_REGULAR_EXPRESSION "director render check:")
      # The same render with its files and preferences named relative to the
      # working directory, without a folder: the run writes them there and
      # gives the same frames and sound.
      set(oa_director_relative_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/director-render-relative")
      file(MAKE_DIRECTORY "${oa_director_relative_dir}")
      file(WRITE "${oa_director_relative_dir}/director-render.conf" "${oa_director_reference_preferences}")
      add_test(NAME native-director-render-relative COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-director-render --snapshot director-render.ppm
        --preferences-file director-render.conf)
      set_tests_properties(native-director-render-relative PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_director_relative_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "${oa_director_render_hashes}"
        FAIL_REGULAR_EXPRESSION "director render check:|filesystem error")
      # The same render drawn by the graphics card's Full tier
      # (--hardware-acceleration=full) on a renderer with no window, its
      # second shot turning the camera: the sound and the world are the processor's
      # render's, pinned as above, the run manifest says the card drew the
      # frames, the live renderer draws every frame of the turned shot, and
      # the frames are pictures, whose hashes differ from one driver to the
      # next and are not pinned. SDL's GPU renderer needs the system's own video driver;
      # where it cannot be made the check skips.
      set(oa_director_render_full_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/director-render-full")
      file(MAKE_DIRECTORY "${oa_director_render_full_dir}")
      file(WRITE "${oa_director_render_full_dir}/director-render.conf" "${oa_director_reference_preferences}")
      add_test(NAME native-director-render-full COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-director-render --hardware-acceleration=full
        --preferences-file "${oa_director_render_full_dir}/director-render.conf")
      set_tests_properties(native-director-render-full PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_director_render_full_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "director render: frames [0-9a-f]+ sound ${oa_director_render_sound}"
        FAIL_REGULAR_EXPRESSION "director render check:")
      # The same render with --renderer=legacy-3d, which runs as Full 3D now
      # that Legacy 3D is no longer a renderer: Full 3D draws every frame of
      # the turned shot, as in the render above.
      set(oa_director_render_legacy_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/director-render-legacy")
      file(MAKE_DIRECTORY "${oa_director_render_legacy_dir}")
      file(WRITE "${oa_director_render_legacy_dir}/director-render.conf" "${oa_director_reference_preferences}")
      add_test(NAME native-director-render-legacy-flag COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-director-render --renderer=legacy-3d
        --preferences-file "${oa_director_render_legacy_dir}/director-render.conf")
      set_tests_properties(native-director-render-legacy-flag PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_director_render_legacy_dir}"
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy"
        SKIP_RETURN_CODE 77
        PASS_REGULAR_EXPRESSION "now run as Full 3D .*director render: the turned view drew [0-9]+ frames as Full 3D"
        FAIL_REGULAR_EXPRESSION "director render check:")
      # Frames drawn between ticks over the headless skirmish's fight leave the
      # world and every whole tick's frame as they are, show units, turrets
      # and projectiles part of the way from one tick to the next, and move
      # a unit, and the ground under a camera tracking it, along the even
      # path frame by frame at 120 frames a second. Drawn as the application
      # loop draws them, with Smooth motion Off every frame shows its tick
      # whole, a tick's frames one picture, and the world is as with it On.
      set(oa_interpolation_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/interpolation")
      file(MAKE_DIRECTORY "${oa_interpolation_dir}")
      add_test(NAME native-interpolation COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-interpolation
        --preferences-file "${oa_interpolation_dir}/interpolation.conf")
      set_tests_properties(native-interpolation PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_interpolation_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "interpolation: [0-9]+ frames between ticks drew"
        FAIL_REGULAR_EXPRESSION "interpolation check:")
      # The other player taken as another machine's, whose records arrive in
      # bursts: its runner is drawn on its playout, moving evenly at 120
      # frames a second where its records alone hold it still and make it
      # jump, on whole ticks too, with the tracking camera and the pointer's
      # pick where it is drawn; the local runner and the world are as without
      # the playout, and with no such player so is every frame. With Smooth
      # motion Off each frame draws the runner where its playout has it at
      # the latest tick, and the world is as with it On.
      set(oa_unit_playout_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/unit-playout")
      file(MAKE_DIRECTORY "${oa_unit_playout_dir}")
      add_test(NAME native-unit-playout COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --mute --check-unit-playout
        --preferences-file "${oa_unit_playout_dir}/unit-playout.conf")
      set_tests_properties(native-unit-playout PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_unit_playout_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        PASS_REGULAR_EXPRESSION "unit playout: [0-9]+ frames drew the other machine's runner evenly"
        FAIL_REGULAR_EXPRESSION "unit playout check:")
      # native-intro-switch, which starts the game with -y, is registered
      # once the extensions are known (cmake/OaExtensions.cmake).
      # The skirmish commander starts with its FBI standing orders; the order
      # page's standing order and toggle buttons clicked through SDL show the
      # selection's orders and the units carry them out. With Shift held, the
      # target markers of moves queued onto gray and black ground show over
      # the fog, which stays around them; without Shift they are not drawn.
      set(oa_orders_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-orders")
      file(MAKE_DIRECTORY "${oa_orders_check_dir}")
      add_test(NAME native-match-orders COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-orders
        --preferences-file "${oa_orders_check_dir}/match-orders.conf")
      set_tests_properties(native-match-orders PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_orders_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Each side's order page, whatever prefix its controls carry, clicked
      # through SDL: the standing order toggles, CLOAK and ON/OFF reach the
      # units, and MOVE sends the commander where the battlefield is clicked.
      set(oa_side_orders_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/side-orders")
      file(MAKE_DIRECTORY "${oa_side_orders_check_dir}")
      add_test(NAME native-side-orders COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-side-orders
        --preferences-file "${oa_side_orders_check_dir}/side-orders.conf")
      set_tests_properties(native-side-orders PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_side_orders_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same order pages over ridge-wide, whose later sides are Ridge5 and Ridge6.
      set(oa_side_orders_wide_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/side-orders-wide")
      file(MAKE_DIRECTORY "${oa_side_orders_wide_dir}")
      add_test(NAME native-side-orders-wide COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-side-orders
        --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-wide"
        --preferences-file "${oa_side_orders_wide_dir}/side-orders-wide.conf")
      set_tests_properties(native-side-orders-wide PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_side_orders_wide_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED limits-fixture
        PASS_REGULAR_EXPRESSION "Ridge5 \\(RD5\\):.*Ridge6 \\(RD6\\):")
      # The skirmish Side button, clicked through every offered side. With
      # more than five sides a right click steps back.
      set(oa_skirmish_sides_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/skirmish-sides")
      file(MAKE_DIRECTORY "${oa_skirmish_sides_dir}")
      add_test(NAME native-skirmish-sides COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-skirmish-sides
        --preferences-file "${oa_skirmish_sides_dir}/skirmish-sides.conf")
      set_tests_properties(native-skirmish-sides PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_skirmish_sides_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      set(oa_skirmish_sides_wide_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/skirmish-sides-wide")
      file(MAKE_DIRECTORY "${oa_skirmish_sides_wide_dir}")
      add_test(NAME native-skirmish-sides-wide COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-skirmish-sides
        --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-sides"
        --preferences-file "${oa_skirmish_sides_wide_dir}/skirmish-sides-wide.conf")
      set_tests_properties(native-skirmish-sides-wide PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} WORKING_DIRECTORY "${oa_skirmish_sides_wide_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED limits-fixture
        PASS_REGULAR_EXPRESSION "7 sides.*back yes")
      # The same Side button when computer players may take only side 1.
      set(oa_skirmish_sides_computer_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/skirmish-sides-computer")
      file(MAKE_DIRECTORY "${oa_skirmish_sides_computer_dir}")
      file(WRITE "${oa_skirmish_sides_computer_dir}/computer-sides.oamod.yaml"
        "oamod: 1\n"
        "id: computer-sides\n"
        "name: Computer sides\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-06, packager: Open Annihilation}\n"
        "identity:\n"
        "  computer-player-sides: [1]\n")
      add_test(NAME native-skirmish-sides-computer COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-skirmish-sides
        --mod "${oa_skirmish_sides_computer_dir}/computer-sides.oamod.yaml"
        --preferences-file "${oa_skirmish_sides_computer_dir}/skirmish-sides-computer.conf")
      set_tests_properties(native-skirmish-sides-computer PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_skirmish_sides_computer_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "computer 1 of")
      # Engine Limits' weapon-type and side rows: 256 and 5 with no profile,
      # at the menu and in a two-slot skirmish.
      set(oa_mod_limits_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mod-limits")
      file(MAKE_DIRECTORY "${oa_mod_limits_check_dir}")
      add_test(NAME native-mod-limits COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mod-limits
        --preferences-file "${oa_mod_limits_check_dir}/mod-limits.conf")
      set_tests_properties(native-mod-limits PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mod_limits_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "menu 256, 5; match 256, 5")
      # The same rows with ridge-wide: the profile's limits at the menu, and
      # how many of each the match loaded. The fixture has seven sides.
      set(oa_mod_limits_wide_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/mod-limits-wide")
      file(MAKE_DIRECTORY "${oa_mod_limits_wide_dir}")
      add_test(NAME native-mod-limits-wide COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-mod-limits
        --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-wide"
        --preferences-file "${oa_mod_limits_wide_dir}/mod-limits-wide.conf")
      set_tests_properties(native-mod-limits-wide PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_mod_limits_wide_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED limits-fixture
        PASS_REGULAR_EXPRESSION "menu 1024, 10; match [0-9]+ of 1024, 7 of 10")
      # A Kbot Lab sent to a point with MOVE and PATROL through SDL input on
      # dummy devices: each Peewee it then builds heads there.
      set(oa_factory_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/factory-orders")
      file(MAKE_DIRECTORY "${oa_factory_check_dir}")
      add_test(NAME native-factory-orders COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-factory-orders
        --preferences-file "${oa_factory_check_dir}/factory-orders.conf")
      set_tests_properties(native-factory-orders PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_factory_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Each factory with a platform builds a unit, which must be drawn over
      # the platform at every camera row of a small scroll until it leaves.
      set(oa_factory_departure_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/factory-departure")
      file(MAKE_DIRECTORY "${oa_factory_departure_dir}")
      add_test(NAME native-factory-departure COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-factory-departure
        --preferences-file "${oa_factory_departure_dir}/factory-departure.conf")
      set_tests_properties(native-factory-departure PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_factory_departure_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        PASS_REGULAR_EXPRESSION "factory departure check: passed")
      # Through SDL input on dummy devices the commander says its select line
      # when clicked and its order line when then clicked onto open ground,
      # each with a sound its SOUND.TDF section offers; and so in a second
      # skirmish started after the first, which nothing the first one said
      # may silence; with +Sing on, the select line sings. Then chosen units
      # destroy themselves in frames of many ticks: the commander's last count
      # is in the log before its forces' end, and the side panel empties.
      # The seed is fixed, for a unit waits a random time after its last count,
      # and one that draws no wait at all dies before the count is read out.
      set(oa_unit_speech_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/unit-speech")
      file(MAKE_DIRECTORY "${oa_unit_speech_check_dir}")
      add_test(NAME native-unit-speech COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-unit-speech --seed 1
        --preferences-file "${oa_unit_speech_check_dir}/unit-speech.conf")
      set_tests_properties(native-unit-speech PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_unit_speech_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # ARMLAB's second page is the ARMDL.GUI download page with the Warrior
      # and Flea its download TDFs name; through SDL input on dummy devices
      # they queue, their counts written in hattfont12 along the bottom of
      # their buttons, come off the middle and end of the queue and build.
      set(oa_download_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/download-builds")
      file(MAKE_DIRECTORY "${oa_download_check_dir}")
      add_test(NAME native-download-builds COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-download-builds
        --preferences-file "${oa_download_check_dir}/download-builds.conf")
      set_tests_properties(native-download-builds PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_download_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Every unit whose first weapon stockpiles, selected through SDL input
      # on dummy devices, opens on its weapon page; the page queues and drops
      # rounds by one and by five, and a round built with another queued
      # stays, with its count, through a save and a load.
      set(oa_stockpile_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/stockpile-builds")
      file(MAKE_DIRECTORY "${oa_stockpile_check_dir}")
      add_test(NAME native-stockpile-builds COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-stockpile-builds
        --preferences-file "${oa_stockpile_check_dir}/stockpile-builds.conf")
      set_tests_properties(native-stockpile-builds PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_stockpile_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Through SDL input on dummy devices, ORDERS, BUILD and the page buttons
      # and keys change the page the commander keeps: selecting a lab and the
      # commander again reopens it, the keys turn through the order page, a
      # page with each repeat of a held one, a save and a load keep it and
      # the selection (the lab alone, not the commander), a unit
      # with no build pages keeps its general page, and with two selected the
      # panel shows the general page and turns no unit's page.
      set(oa_unit_page_memory_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/unit-page-memory")
      file(MAKE_DIRECTORY "${oa_unit_page_memory_check_dir}")
      add_test(NAME native-unit-page-memory COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-unit-page-memory
        --preferences-file "${oa_unit_page_memory_check_dir}/unit-page-memory.conf")
      set_tests_properties(native-unit-page-memory PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_unit_page_memory_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A skirmish paused with the Pause key and saved from the in-game menu
      # loads running from the command line, with its pause bit clear; loaded
      # from the dialog, and started again with Restart, it stands paused
      # until Pause is pressed. Pause then holds it and lets it go again, and
      # so does the in-game menu. A skirmish saved running draws the sonar
      # station after the first frame's steps. The moving trees of a loaded
      # battle start from their first frames.
      set(oa_paused_save_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/paused-save")
      file(MAKE_DIRECTORY "${oa_paused_save_check_dir}")
      add_test(NAME native-paused-save COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-paused-save
        --preferences-file "${oa_paused_save_check_dir}/paused-save.conf")
      set_tests_properties(native-paused-save PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_paused_save_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Units' names and descriptions in each language the game data holds,
      # and in the language the system's preferred locale chooses: through
      # SDL input on dummy devices, the commander's build buttons show their
      # unit files' names and descriptions in the language at the bottom
      # bar's NAME and DESCRIPTION, and the commander its name at UNITNAME;
      # put back to English, the same places show the files' own texts. In
      # the language the in-game menu's exit menu captions RESTART as the
      # game data translates it, and no caption of it runs past its button.
      foreach(oa_language_case IN ITEMS "english;en;en" "german;de;de" "french;fr;fr" "italian;it;it"
          "spanish;es;es" "system;system;fr")
        list(GET oa_language_case 0 oa_language_name)
        list(GET oa_language_case 1 oa_language_choice)
        list(GET oa_language_case 2 oa_language_tag)
        set(oa_language_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/unit-language-${oa_language_name}")
        file(MAKE_DIRECTORY "${oa_language_check_dir}")
        file(WRITE "${oa_language_check_dir}/unit-language.conf"
          "open-annihilation-preferences 1\n\"open-annihilation.language\" \"${oa_language_choice}\"\n")
        add_test(NAME native-unit-language-${oa_language_name} COMMAND oa-game --game-dir "${OA_GAME_DIR}"
          --skip-intro --mute --check-unit-language ${oa_language_tag}
          --preferences-file "${oa_language_check_dir}/unit-language.conf")
        set_tests_properties(native-unit-language-${oa_language_name} PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_language_check_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_PREFERRED_LOCALES=fr_CA,de_DE")
      endforeach()
      # The language changed in the settings over the main menu and over a
      # skirmish's in-game menu, from Simplified Chinese to English, German
      # and back: after each change, the settings closed with OK, the screen
      # under them shows what it shows opened again in the language, and
      # back in Chinese what it showed as the run started in it. In Chinese
      # every caption over the match's pictures shows each of its
      # characters in the pack's face. The test fixture pack installs first.
      # --check-language TAG starts it in an installed pack's language instead.
      set(oa_language_switch_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-switch")
      file(MAKE_DIRECTORY "${oa_language_switch_check_dir}")
      file(WRITE "${oa_language_switch_check_dir}/language-switch.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"zh-Hans\"\n")
      add_test(NAME native-language-switch COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-language-switch
        --preferences-file "${oa_language_switch_check_dir}/language-switch.conf")
      set_tests_properties(native-language-switch PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_language_switch_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Every Open Annihilation screen in English, German, French, Spanish,
      # Italian and Simplified Chinese, at 640x480, 960x540 and 1280x720
      # (Compact, Regular and Large at 1x), in the classic look (the named
      # file's own). A text wider than its box, or drawn across another
      # text, fails the check and names the screen, the language and the
      # text. The Chinese fixture installs first. --check-language TAG names
      # another language, an installed pack's, to check in place of these.
      set(oa_text_fit_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/text-fit")
      file(MAKE_DIRECTORY "${oa_text_fit_check_dir}")
      file(WRITE "${oa_text_fit_check_dir}/text-fit.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"en\"\n\"open-annihilation.first-run\" \"done\"\n")
      add_test(NAME native-text-fit COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-text-fit --dplay-port 0
        --preferences-file "${oa_text_fit_check_dir}/text-fit.conf")
      set_tests_properties(native-text-fit PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_text_fit_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same in only the language --check-language names, which an
      # installed pack shows: the Chinese fixture here, a translator's own
      # pack (uk) on their machine.
      set(oa_text_fit_language_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/text-fit-language")
      file(MAKE_DIRECTORY "${oa_text_fit_language_check_dir}")
      file(WRITE "${oa_text_fit_language_check_dir}/text-fit.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"en\"\n\"open-annihilation.first-run\" \"done\"\n")
      add_test(NAME native-text-fit-language COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-text-fit --check-language zh-Hans --dplay-port 0
        --preferences-file "${oa_text_fit_language_check_dir}/text-fit.conf")
      set_tests_properties(native-text-fit-language PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_text_fit_language_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same two in the modern look: OA's screens in Barlow, each size
      # class's text at its steps on the type scale.
      set(oa_text_fit_modern_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/text-fit-modern")
      file(MAKE_DIRECTORY "${oa_text_fit_modern_check_dir}")
      file(WRITE "${oa_text_fit_modern_check_dir}/text-fit.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"en\"\n\"open-annihilation.first-run\" \"done\"\n\"open-annihilation.ui.look\" \"modern\"\n")
      add_test(NAME native-text-fit-modern COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-text-fit --dplay-port 0
        --preferences-file "${oa_text_fit_modern_check_dir}/text-fit.conf")
      set_tests_properties(native-text-fit-modern PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_text_fit_modern_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      set(oa_text_fit_language_modern_check_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/text-fit-language-modern")
      file(MAKE_DIRECTORY "${oa_text_fit_language_modern_check_dir}")
      file(WRITE "${oa_text_fit_language_modern_check_dir}/text-fit.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"en\"\n\"open-annihilation.first-run\" \"done\"\n\"open-annihilation.ui.look\" \"modern\"\n")
      add_test(NAME native-text-fit-language-modern COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-text-fit --check-language zh-Hans --dplay-port 0
        --preferences-file "${oa_text_fit_language_modern_check_dir}/text-fit.conf")
      set_tests_properties(native-text-fit-language-modern PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_text_fit_language_modern_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The match dialog check in the Chinese fixture's language, which the
      # modern fonts draw: the briefing's rows and its MORE caption keep to
      # their boxes, and the dialogs' texts and quick keys are the ones the
      # language gives. A translator's own pack is checked the same way, with
      # its language in the preferences file.
      set(oa_match_dialogs_language_check_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-dialogs-language")
      file(MAKE_DIRECTORY "${oa_match_dialogs_language_check_dir}")
      file(WRITE "${oa_match_dialogs_language_check_dir}/match-dialogs.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"zh-Hans\"\n\"open-annihilation.first-run\" \"done\"\n")
      add_test(NAME native-match-dialogs-language COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-dialogs
        --preferences-file "${oa_match_dialogs_language_check_dir}/match-dialogs.conf")
      set_tests_properties(native-match-dialogs-language PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_match_dialogs_language_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Each language-notice check rewrites its preferences. The starting
      # file is copied over the live one before every run, and anything else
      # the check leaves in its folder, which a later run would read, is removed.
      file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-notice-reset.cmake" [=[
if(NOT DEFINED dir OR NOT DEFINED live OR NOT DEFINED start)
  message(FATAL_ERROR "language-notice reset needs dir, live and start")
endif()
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E copy "${dir}/${start}" "${dir}/${live}"
  COMMAND_ERROR_IS_FATAL ANY)
set(player "${dir}/Open Annihilation")
if(EXISTS "${player}/Registries.yaml.start")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E copy
      "${player}/Registries.yaml.start" "${player}/Registries.yaml"
    COMMAND_ERROR_IS_FATAL ANY)
endif()
file(GLOB entries LIST_DIRECTORIES true "${dir}/*")
foreach(entry IN LISTS entries)
  cmake_path(GET entry FILENAME name)
  if(name STREQUAL live OR name STREQUAL start OR name STREQUAL "Open Annihilation"
      OR name MATCHES "\\.offline-seed$")
    continue()
  endif()
  file(REMOVE_RECURSE "${entry}")
endforeach()
file(GLOB player_entries LIST_DIRECTORIES true "${player}/*")
foreach(entry IN LISTS player_entries)
  cmake_path(GET entry FILENAME name)
  if(name STREQUAL "Registries.yaml" OR name STREQUAL "Registries.yaml.start")
    continue()
  endif()
  file(REMOVE_RECURSE "${entry}")
endforeach()
]=])
      # A language the setting names that is only available: the notice over
      # the main menu names it, says it cannot be downloaded yet, and Use
      # English stores English. No catalogue is offered, so the built-in
      # registry's list cannot supply the pack.
      set(oa_language_notice_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-notice")
      file(MAKE_DIRECTORY "${oa_language_notice_check_dir}/Open Annihilation")
      file(WRITE "${oa_language_notice_check_dir}/language-notice.start.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"zh-Hans\"\n")
      file(WRITE "${oa_language_notice_check_dir}/Open Annihilation/Registries.yaml"
        "registries: []\ndisabled: [coreprime]\n")
      file(WRITE "${oa_language_notice_check_dir}/Open Annihilation/Registries.yaml.start"
        "registries: []\ndisabled: [coreprime]\n")
      add_test(NAME language-notice-clean COMMAND ${CMAKE_COMMAND}
        -Ddir=${oa_language_notice_check_dir}
        -Dlive=language-notice.conf
        -Dstart=language-notice.start.conf
        -P "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-notice-reset.cmake")
      set_tests_properties(language-notice-clean PROPERTIES FIXTURES_SETUP language-notice-clean)
      add_test(NAME native-language-notice COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-language-notice
        --preferences-file "${oa_language_notice_check_dir}/language-notice.conf")
      set_tests_properties(native-language-notice PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_language_notice_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED language-notice-clean)
      # System default, with the operating system asking for Simplified
      # Chinese: the same notice, and Use English remembers that language.
      set(oa_language_notice_system_check_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-notice-system")
      file(MAKE_DIRECTORY "${oa_language_notice_system_check_dir}/Open Annihilation")
      file(WRITE "${oa_language_notice_system_check_dir}/language-notice-system.start.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"system\"\n")
      file(WRITE "${oa_language_notice_system_check_dir}/Open Annihilation/Registries.yaml"
        "registries: []\ndisabled: [coreprime]\n")
      file(WRITE "${oa_language_notice_system_check_dir}/Open Annihilation/Registries.yaml.start"
        "registries: []\ndisabled: [coreprime]\n")
      add_test(NAME language-notice-system-clean COMMAND ${CMAKE_COMMAND}
        -Ddir=${oa_language_notice_system_check_dir}
        -Dlive=language-notice-system.conf
        -Dstart=language-notice-system.start.conf
        -P "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-notice-reset.cmake")
      set_tests_properties(language-notice-system-clean PROPERTIES
        FIXTURES_SETUP language-notice-system-clean)
      add_test(NAME native-language-notice-system COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-language-notice
        --preferences-file "${oa_language_notice_system_check_dir}/language-notice-system.conf")
      set_tests_properties(native-language-notice-system PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_language_notice_system_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_PREFERRED_LOCALES=zh_CN"
        FIXTURES_REQUIRED language-notice-system-clean)
      # The language registry with the pseudo pack installed in the player's
      # Languages folder, beside the preferences file: each live language is
      # named, English first and the built-ins in their order, the pack as
      # installed with the word Pseudo, and the run shows it. The pack is
      # copied into the check's own folder, never into the game data.
      set(oa_language_registry_check_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/language-registry")
      file(MAKE_DIRECTORY "${oa_language_registry_check_dir}")
      file(WRITE "${oa_language_registry_check_dir}/language-registry.conf"
        "open-annihilation-preferences 1\n\"open-annihilation.language\" \"en-XA\"\n")
      add_test(NAME language-registry-pack COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/src/data/languages/tests/pseudo-pack"
        "${oa_language_registry_check_dir}/Open Annihilation/Languages/en-XA")
      set_tests_properties(language-registry-pack PROPERTIES FIXTURES_SETUP language-registry-pack)
      add_test(NAME native-language-registry COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-language-registry
        --preferences-file "${oa_language_registry_check_dir}/language-registry.conf")
      set_tests_properties(native-language-registry PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_language_registry_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED language-registry-pack)
      # The commander's build pages on windows from 640x480 to 5120x2880,
      # walked with NEXT through SDL input on dummy devices: each fits the
      # side column, the same build buttons are reachable on every window and
      # the strip under the column builds nothing.
      set(oa_side_column_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/side-column")
      file(MAKE_DIRECTORY "${oa_side_column_check_dir}")
      add_test(NAME native-side-column COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-side-column
        --preferences-file "${oa_side_column_check_dir}/side-column.conf")
      set_tests_properties(native-side-column PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_side_column_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The top and bottom bars of a skirmish played on each of two sides, on
      # windows of 4:3 and wider from 640x480 to 2560x1080: each reaches the
      # window's right edge with art in every column, and holds the side's
      # PANELTOP and PANELBOT where the game places them on a screen that
      # wide.
      set(oa_match_bars_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-bars")
      file(MAKE_DIRECTORY "${oa_match_bars_check_dir}")
      add_test(NAME native-match-bars COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-bars
        --preferences-file "${oa_match_bars_check_dir}/match-bars.conf")
      set_tests_properties(native-match-bars PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_match_bars_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same with ui.resource-panel on: on the 4:3 and 5:4 windows wider
      # than 1024 pixels the chrome is drawn smaller, so that the top bar
      # holds the clock line, with the game time and, with the console's
      # Clock on, without it; without it the line also goes in the bar at
      # 1024x600, where the bar reaches past it, and stays on the battlefield
      # at 640x480, 800x600 and 1024x768, where it does not; the bars still
      # reach the window's right edge with the side's art where the game
      # places it.
      set(oa_match_bars_panel_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-bars-resource-panel")
      file(MAKE_DIRECTORY "${oa_match_bars_panel_dir}")
      file(WRITE "${oa_match_bars_panel_dir}/resource-panel.oamod.yaml"
        "oamod: 1\n"
        "id: resource-panel\n"
        "name: Resource panel\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-07, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.resource-panel: true\n")
      add_test(NAME native-match-bars-resource-panel COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-bars
        --mod "${oa_match_bars_panel_dir}/resource-panel.oamod.yaml"
        --preferences-file "${oa_match_bars_panel_dir}/match-bars.conf")
      set_tests_properties(native-match-bars-resource-panel PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_match_bars_panel_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same with HUD scaling Off: the side column and both bars at the
      # original game's size on every window, still reaching the window's
      # right edge with the side's art, and the clock line placed by the
      # same rule: on the battlefield at 1024x768 and in two sections at
      # 1280x1024 and 1920x1080; with the console's Clock on, in the top
      # bar's first section at 800x600 and 1024x768, and on the battlefield
      # at 640x480.
      set(oa_match_bars_unscaled_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/match-bars-hud-scaling-off")
      file(MAKE_DIRECTORY "${oa_match_bars_unscaled_dir}")
      file(WRITE "${oa_match_bars_unscaled_dir}/match-bars.conf"
        "open-annihilation-preferences 1\n"
        "\"open-annihilation.hud-scaling\" \"0\"\n")
      add_test(NAME native-match-bars-hud-scaling-off COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-match-bars
        --mod "${oa_match_bars_panel_dir}/resource-panel.oamod.yaml"
        --preferences-file "${oa_match_bars_unscaled_dir}/match-bars.conf")
      set_tests_properties(native-match-bars-hud-scaling-off PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_match_bars_unscaled_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The pages of a builder of one page, one of several, a factory and a
      # unit that builds nothing, on windows from 640x480 to 2560x1440,
      # walked with NEXT, PREV, ORDERS and BUILD through SDL input on dummy
      # devices: the side column keeps the interface's width and scale, every
      # page is drawn whole as its file places it, and each control the side
      # column draws, the radar and the battlefield's edge take a click where
      # they are drawn.
      set(oa_unit_pages_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/unit-pages")
      file(MAKE_DIRECTORY "${oa_unit_pages_check_dir}")
      add_test(NAME native-unit-pages COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-unit-pages whole:ARMMLV,ARMCOM,ARMLAB,ARMPW
        --preferences-file "${oa_unit_pages_check_dir}/unit-pages.conf")
      set_tests_properties(native-unit-pages PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_unit_pages_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # An ARMCK given PATROL through SDL input past map features with the
      # metal store empty takes RepairPatrol, reclaims one on its way, is
      # credited with it and patrols on.
      set(oa_patrol_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/patrol-reclaim")
      file(MAKE_DIRECTORY "${oa_patrol_check_dir}")
      add_test(NAME native-patrol-reclaim COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-patrol-reclaim
        --preferences-file "${oa_patrol_check_dir}/patrol-reclaim.conf")
      set_tests_properties(native-patrol-reclaim PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_patrol_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The selected commander's pointer moved over several kinds of tree,
      # another reclaimable feature and a wreck through SDL input shows
      # Reclaim wherever its ground point is on their footprints and Move on
      # the open ground around them. Over the first tree, Settings opened over
      # the in-game menu and a screen of the OA layer that is not modal each
      # show the arrow, the OA Settings button too, the cursor beside that
      # screen stays the match's, and Reclaim shows again once each closes.
      # Under the fog a tree on mapped ground
      # shows Reclaim and a click there gives a Reclaim, which the commander
      # carries out; a tree on ground never mapped shows Move and takes a Move.
      # A construction kbot's and a flying construction aircraft's Reclaim of
      # a tree stand on the ground where the tree does, so that their markers
      # are drawn on it; the order overlays are drawn into
      # reclaim-order-overlays.png in the test's folder.
      set(oa_reclaim_cursor_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/reclaim-cursor")
      file(MAKE_DIRECTORY "${oa_reclaim_cursor_dir}")
      add_test(NAME native-reclaim-cursor COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-reclaim-cursor
        --preferences-file "${oa_reclaim_cursor_dir}/reclaim-cursor.conf")
      set_tests_properties(native-reclaim-cursor PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_reclaim_cursor_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # On Coast To Coast, a Skeeter's and a Crusader's wrecks sunk to the
      # sea bed and a Stumpy's wreck on high ground show Reclaim where each
      # is drawn, half way down too, and not over the water above where the
      # ship went down; a click on each gives its Reclaim. The pictures of
      # the cursor at each pointer checked go into the test's folder.
      set(oa_wreck_pick_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/wreck-pick")
      file(MAKE_DIRECTORY "${oa_wreck_pick_dir}")
      add_test(NAME native-wreck-pick COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-wreck-pick
        --preferences-file "${oa_wreck_pick_dir}/wreck-pick.conf")
      set_tests_properties(native-wreck-pick PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_wreck_pick_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # On Slated Fate under a profile with ui.map-features-ignore-los on, a
      # running skirmish draws the dragon's teeth the map placed out of sight,
      # and hides them with the hack off.
      set(oa_map_feature_sight_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/map-feature-sight")
      file(MAKE_DIRECTORY "${oa_map_feature_sight_dir}")
      file(WRITE "${oa_map_feature_sight_dir}/map-feature-sight.oamod.yaml"
        "oamod: 1\n"
        "id: map-feature-sight\n"
        "name: Map feature sight\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-12-25, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.map-features-ignore-los: true\n")
      add_test(NAME native-map-feature-sight COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-map-feature-sight
        --mod "${oa_map_feature_sight_dir}/map-feature-sight.oamod.yaml"
        --preferences-file "${oa_map_feature_sight_dir}/map-feature-sight.conf")
      set_tests_properties(native-map-feature-sight PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_map_feature_sight_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        SKIP_RETURN_CODE 77)
      # On Steel Jungle, metal patches on the sea bed, one in open water, one
      # on the shallows of a shore and one at the west edge of a Skeeter's
      # sight, drawn at zoom 1 in the Off, Basic and Full tiers on SDL's
      # software renderer taken as capable: with the water's effects off and
      # the fog Classic, Basic and Full draw the processor's pixels over each
      # patch, in sight, at the edge of sight and at the edge of never-mapped
      # ground; with the water's effects at their defaults, Full draws the
      # patches in the processor's colours, not darkened and tinted blue;
      # with the fog Smooth, the edge's patch takes the fog pixel by pixel as
      # the ground under it does. Pictures of each case in each tier go to
      # local/reports. Skips under 2 GiB of memory.
      set(oa_underwater_features_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/underwater-features")
      file(MAKE_DIRECTORY "${oa_underwater_features_dir}")
      file(WRITE "${oa_underwater_features_dir}/underwater-features.conf"
        "open-annihilation-preferences 1\n")
      add_test(NAME native-underwater-features COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-underwater-features --hardware-acceleration --force-capable
        --preferences-file "${oa_underwater_features_dir}/underwater-features.conf")
      set_tests_properties(native-underwater-features PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_underwater_features_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Under a profile with ui.click-snap (wreck radius 1, mex radius 3), the
      # selected commander's RECLAIM, through SDL input, shows the Reclaim
      # cursor on open ground one cell beside a wreck, and a click there gives
      # a Reclaim of the wreck, plain and queued with Shift; with Alt held, or
      # two cells away, the cursor is the arrow and the click gives nothing,
      # and with no order armed the click moves there. A Metal Extractor's
      # build click beside a deposit is placed on it.
      set(oa_click_snap_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/click-snap")
      file(MAKE_DIRECTORY "${oa_click_snap_dir}")
      file(WRITE "${oa_click_snap_dir}/click-snap.oamod.yaml"
        "oamod: 1\n"
        "id: click-snap\n"
        "name: Click snap\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-23, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.click-snap: {mex-default: 3, mex-max: 3, wreck-default: 1, wreck-max: 1}\n")
      add_test(NAME native-click-snap COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-click-snap
        --mod "${oa_click_snap_dir}/click-snap.oamod.yaml"
        --preferences-file "${oa_click_snap_dir}/click-snap.conf")
      set_tests_properties(native-click-snap PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_click_snap_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same without the hack: RECLAIM one cell beside the wreck shows
      # the arrow and a click there gives nothing.
      set(oa_click_snap_off_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/click-snap-off")
      file(MAKE_DIRECTORY "${oa_click_snap_off_dir}")
      add_test(NAME native-click-snap-off COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-click-snap
        --preferences-file "${oa_click_snap_off_dir}/click-snap-off.conf")
      set_tests_properties(native-click-snap-off PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_click_snap_off_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Under a profile with ui.player-mute, ".mute NAME" typed in the chat
      # line is not sent and hides that player's next chat line, and
      # ".unmute NAME" typed in the silent player's window is not said there.
      set(oa_player_mute_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/player-mute")
      file(MAKE_DIRECTORY "${oa_player_mute_dir}")
      file(WRITE "${oa_player_mute_dir}/player-mute.oamod.yaml"
        "oamod: 1\n"
        "id: player-mute\n"
        "name: Player mute\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-12-25, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.player-mute: true\n")
      add_test(NAME native-player-mute COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-player-mute
        --mod "${oa_player_mute_dir}/player-mute.oamod.yaml"
        --preferences-file "${oa_player_mute_dir}/player-mute.conf")
      set_tests_properties(native-player-mute PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_player_mute_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A skirmish on Kill the Middle, whose map holds geothermal vents in
      # the rows past its bottom edge: the build cursor refuses every
      # geothermal site over them that the simulation lets through, from the
      # pointer past the edge too, and places sites within the map.
      set(oa_build_past_edge_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/build-past-edge")
      file(MAKE_DIRECTORY "${oa_build_past_edge_dir}")
      file(WRITE "${oa_build_past_edge_dir}/build-past-edge.conf"
        "open-annihilation-preferences 1\n"
        "\"Total Annihilation|SkirmishMap\" \"Kill the Middle\"\n"
        "\"open-annihilation.view-past-map-edge\" \"50\"\n")
      add_test(NAME native-build-past-edge COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-build-past-edge
        --preferences-file "${oa_build_past_edge_dir}/build-past-edge.conf")
      set_tests_properties(native-build-past-edge PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_build_past_edge_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # A tower placed under the build cursor with ui.build-preview on, in
      # the standard, Basic and Full tiers at zoom 0.5, 1 and 2: drawn at
      # every tick of two of its pulses, each frame twice, its pictures
      # repeat every pulse and at no shorter period, a frame drawn again
      # shows the same, and it lies within the finished tower's picture at
      # its site, reaching the same top. Skips under 2 GiB.
      set(oa_build_preview_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/build-preview")
      file(MAKE_DIRECTORY "${oa_build_preview_dir}")
      file(WRITE "${oa_build_preview_dir}/build-preview.oamod.yaml"
        "oamod: 1\n"
        "id: build-preview\n"
        "name: Build preview\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-06, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.build-preview: true\n")
      add_test(NAME native-build-preview COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-build-preview --hardware-acceleration=full --force-capable
        --mod "${oa_build_preview_dir}/build-preview.oamod.yaml"
        --preferences-file "${oa_build_preview_dir}/build-preview.conf")
      set_tests_properties(native-build-preview PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_build_preview_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The in-game briefing, the save dialog and the help dialog over a
      # paused CORE mission at sea, in the standard, Basic and Full tiers at
      # zoom 1, 1.5, 2 and 0.5: the frame presented with each dialog equals
      # the frame presented without it in every battlefield pixel outside the
      # dialog's panel, the units' among them; at a raised display gamma the
      # Full tier's within half a step of the gamma's levels. Like
      # native-live-renderer it leaves the video driver to the environment,
      # so that on a machine with a graphics card it draws on the card, and
      # on SDL's dummy driver on its software renderer. The battlefield's
      # effects keep their settings' defaults. Skips under 2 GiB.
      set(oa_dialog_backdrop_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/dialog-backdrop")
      file(MAKE_DIRECTORY "${oa_dialog_backdrop_dir}")
      file(WRITE "${oa_dialog_backdrop_dir}/dialog-backdrop.conf" "open-annihilation-preferences 1\n")
      add_test(NAME native-dialog-backdrop COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-dialog-backdrop --hardware-acceleration=full --force-capable
        --preferences-file "${oa_dialog_backdrop_dir}/dialog-backdrop.conf")
      set_tests_properties(native-dialog-backdrop PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_dialog_backdrop_dir}" SKIP_RETURN_CODE 77
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy")
      # SHARE.GUI in a 1024x768 window: as the game ships it at the
      # interface's scale, and as a mod laid out for 1024x768 has it at its
      # own size where the game places it. The scratch mod folder starts
      # empty; the check writes the mod's SHARE.GUI there.
      set(oa_share_dialog_size_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/share-dialog-size")
      file(MAKE_DIRECTORY "${oa_share_dialog_size_dir}")
      file(MAKE_DIRECTORY "${oa_share_dialog_size_dir}/mod")
      add_test(NAME native-share-dialog-size COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-share-dialog-size
        --mod-dir "${oa_share_dialog_size_dir}/mod"
        --snapshot "${oa_share_dialog_size_dir}/share-dialog-size.ppm"
        --preferences-file "${oa_share_dialog_size_dir}/share-dialog-size.conf")
      set_tests_properties(native-share-dialog-size PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_share_dialog_size_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The screen's edges scrolling the camera, in full screen and in a
      # window, and both interface types' pointer buttons, through SDL input:
      # left clicks and right presses on open ground, units and the radar,
      # shift clicks taking queued orders and a build site back, letting
      # Shift go ending an armed order or building given with it, mouse look,
      # right clicks beside the in-game menu, one dropping the selection
      # closing it and resuming the game, the Pause key's pause kept, a
      # group's moves and patrols in its shape, a solar collector selected
      # with it given no patrol, and a factory build button's right click
      # taking its type off the queue; the unit info panel in both interface
      # types: right and left clicks on it and beside it, its keys, a drag
      # from it starting no box, the side column's buttons and quick keys
      # doing nothing under it, the radar still moving the view, and a box
      # that selects nothing closing it;
      # and the system's pointer in place of the game's cursor without the focus.
      set(oa_pointer_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/pointer-interfaces")
      file(MAKE_DIRECTORY "${oa_pointer_check_dir}")
      add_test(NAME native-pointer-interfaces COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-pointer-interfaces
        --preferences-file "${oa_pointer_check_dir}/pointer-interfaces.conf")
      set_tests_properties(native-pointer-interfaces PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_pointer_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Every key, click and wheel the match answers, compared with the table.
      set(oa_key_table_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table")
      file(MAKE_DIRECTORY "${oa_key_table_dir}")
      add_test(NAME native-key-table COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/base.tsv"
        --preferences-file "${oa_key_table_dir}/key-table.conf")
      set_tests_properties(native-key-table PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Escape still closes the chat line and Settings when every other key
      # the layout names has moved.
      set(oa_key_table_escape_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-escape-kept")
      file(MAKE_DIRECTORY "${oa_key_table_escape_dir}")
      add_test(NAME native-key-table-escape-kept COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/escape-kept.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/escape-kept"
        --preferences-file "${oa_key_table_escape_dir}/key-table.conf")
      set_tests_properties(native-key-table-escape-kept PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_escape_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same rows with Attack on Q and Stop on J.
      set(oa_key_table_moved_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-moved-orders")
      file(MAKE_DIRECTORY "${oa_key_table_moved_dir}")
      add_test(NAME native-key-table-moved-orders COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/moved-orders.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/moved-orders"
        --preferences-file "${oa_key_table_moved_dir}/key-table.conf")
      set_tests_properties(native-key-table-moved-orders PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_moved_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Slow keys, bounce keys, the player's repeat and the drag threshold.
      set(oa_key_timing_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-timing")
      file(MAKE_DIRECTORY "${oa_key_timing_dir}")
      add_test(NAME native-key-timing COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-key-timing --trace-input --resolution 640x480
        --preferences-file "${oa_key_timing_dir}/key-timing.conf")
      set_tests_properties(native-key-timing PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_timing_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The numpad moves the pointer, clicks and holds a button.
      set(oa_pointer_keys_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/pointer-keys")
      file(MAKE_DIRECTORY "${oa_pointer_keys_dir}")
      add_test(NAME native-pointer-keys COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-pointer-keys --trace-input --resolution 640x480
        --preferences-file "${oa_pointer_keys_dir}/pointer-keys.conf")
      set_tests_properties(native-pointer-keys PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_pointer_keys_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same rows with the left and right mouse buttons exchanged, under
      # a layout that exchanges those roles.
      set(oa_key_table_swapped_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-swapped-buttons")
      file(MAKE_DIRECTORY "${oa_key_table_swapped_dir}")
      add_test(NAME native-key-table-swapped-buttons COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table
          "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/swapped-buttons/swapped-buttons.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/swapped-buttons"
        --preferences-file "${oa_key_table_swapped_dir}/key-table.conf")
      set_tests_properties(native-key-table-swapped-buttons PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_swapped_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The minimap's buttons as the player binds them: Minimap jump on the
      # middle and right buttons gives no order, and with Minimap scroll
      # unbound the left button does not move the view.
      set(oa_key_table_minimap_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-minimap-buttons")
      file(MAKE_DIRECTORY "${oa_key_table_minimap_dir}")
      add_test(NAME native-key-table-minimap-buttons COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table
          "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/minimap-buttons/minimap-buttons.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/minimap-buttons"
        --preferences-file "${oa_key_table_minimap_dir}/key-table.conf")
      set_tests_properties(native-key-table-minimap-buttons PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_minimap_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same rows again, plus the ones that exist only with the twelve
      # catalogue hacks turned on.
      set(oa_key_table_hacks_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-hacks")
      file(MAKE_DIRECTORY "${oa_key_table_hacks_dir}")
      file(WRITE "${oa_key_table_hacks_dir}/key-table-hacks.oamod.yaml"
        "oamod: 1\n"
        "id: key-table-hacks\n"
        "name: Key table hacks\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-25, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.megamap: true\n"
        "  ui.whiteboard: true\n"
        "  ui.resource-panel: true\n"
        "  ui.selection-shortcuts: true\n"
        "  ui.build-tools: true\n"
        "  ui.click-snap: {mex-default: 3, mex-max: 3, wreck-default: 1, wreck-max: 1}\n"
        "  ui.build-preview: true\n"
        "  ui.options-dialog: true\n"
        "  ui.display-modes: true\n"
        "  console.key-remaps: true\n"
        "  teams.alliance-menu-all-game-types: true\n"
        "  units.build-rotation: true\n")
      add_test(NAME native-key-table-hacks COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/hacks.tsv"
        --mod "${oa_key_table_hacks_dir}/key-table-hacks.oamod.yaml"
        --preferences-file "${oa_key_table_hacks_dir}/key-table.conf")
      set_tests_properties(native-key-table-hacks PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_hacks_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Every mouse and wheel command away from its default button, without a
      # mod and with the twelve hacks.
      set(oa_key_table_moved_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-moved-mouse")
      file(MAKE_DIRECTORY "${oa_key_table_moved_dir}")
      add_test(NAME native-key-table-moved-mouse COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table
          "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/moved-mouse/moved-mouse.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/moved-mouse"
        --preferences-file "${oa_key_table_moved_dir}/key-table.conf")
      set_tests_properties(native-key-table-moved-mouse PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_moved_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      set(oa_key_table_moved_hacks_dir
        "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-moved-mouse-hacks")
      file(MAKE_DIRECTORY "${oa_key_table_moved_hacks_dir}")
      add_test(NAME native-key-table-moved-mouse-hacks COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table
          "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/moved-mouse/hacks.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/moved-mouse"
        --mod "${oa_key_table_hacks_dir}/key-table-hacks.oamod.yaml"
        --preferences-file "${oa_key_table_moved_hacks_dir}/key-table.conf")
      set_tests_properties(native-key-table-moved-mouse-hacks PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_moved_hacks_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The new actions, bound by a layout. The megamap hack is on so a
      # double-click can close the megamap; Mouse wheel zoom stays on until
      # a row turns it off.
      set(oa_key_table_new_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-new-actions")
      file(MAKE_DIRECTORY "${oa_key_table_new_dir}")
      file(WRITE "${oa_key_table_new_dir}/key-table-new-actions.oamod.yaml"
        "oamod: 1\n"
        "id: key-table-new-actions\n"
        "name: Key table new actions\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-26, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.megamap: true\n")
      add_test(NAME native-key-table-new-actions COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table
          "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/new-actions/new-actions.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/new-actions"
        --mod "${oa_key_table_new_dir}/key-table-new-actions.oamod.yaml"
        --preferences-file "${oa_key_table_new_dir}/key-table.conf")
      set_tests_properties(native-key-table-new-actions PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_new_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Category words, bound by a layout. A second press of J reaches one
      # construction kbot spawned off screen.
      set(oa_key_table_tags_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-table-tags")
      file(MAKE_DIRECTORY "${oa_key_table_tags_dir}")
      add_test(NAME native-key-table-tags COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute
        --check-key-table "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/tags.tsv"
        --keys "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/tags"
        --preferences-file "${oa_key_table_tags_dir}/key-table.conf")
      set_tests_properties(native-key-table-tags PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_table_tags_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Latched Shift and Space, then sticky Ctrl and Alt, on a skirmish,
      # with a layout that lists those two holds; the pointer over QUEUE's
      # chip shows the arrow, and the order cursor under it and where it
      # lay once it goes; a click on the chip gives no order and changes no
      # selection, and one just under it orders.
      set(oa_key_latches_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/key-latches")
      file(MAKE_DIRECTORY "${oa_key_latches_dir}")
      file(WRITE "${oa_key_latches_dir}/oakeys.yaml"
        "oakeys: 1\n"
        "id: key-latches\n"
        "name: \"Key latches\"\n"
        "version: \"1.0\"\n"
        "author: {name: \"Open Annihilation\"}\n"
        "tags: [grid]\n"
        "base: oa-default\n"
        "helpers:\n"
        "  toggle: [\"order.queue-modifier\", \"game.status-strip\"]\n")
      add_test(NAME native-key-latches COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-key-latches
        --keys "${oa_key_latches_dir}/oakeys.yaml"
        --snapshot "${oa_key_latches_dir}/key-latches.ppm"
        --preferences-file "${oa_key_latches_dir}/key-latches.conf")
      set_tests_properties(native-key-latches PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_key_latches_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The chat line, a whiteboard marker's text and a save's name: the
      # editing keys, typing and a paste, with a layout that gives End, Delete
      # and Backspace to the camera, which keeps its view meanwhile.
      set(oa_typed_lines_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/typed-lines")
      file(MAKE_DIRECTORY "${oa_typed_lines_dir}")
      file(WRITE "${oa_typed_lines_dir}/typed-lines.oamod.yaml"
        "oamod: 1\n"
        "id: typed-lines\n"
        "name: Typed lines\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-12-25, packager: Open Annihilation}\n"
        "hacks:\n"
        "  ui.whiteboard: true\n")
      file(WRITE "${oa_typed_lines_dir}/oakeys.yaml"
        "oakeys: 1\n"
        "id: typed-lines\n"
        "name: \"Typed lines\"\n"
        "version: \"1.0\"\n"
        "author: {name: \"Open Annihilation\"}\n"
        "tags: [grid]\n"
        "base: oa-default\n"
        "bindings:\n"
        "  camera.zoom-in-key: [End]\n"
        "  camera.zoom-out-key: [Delete]\n"
        "  camera.zoom-reset: [Backspace]\n")
      add_test(NAME native-typed-lines COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-typed-lines
        --mod "${oa_typed_lines_dir}/typed-lines.oamod.yaml"
        --keys "${oa_typed_lines_dir}/oakeys.yaml"
        --preferences-file "${oa_typed_lines_dir}/typed-lines.conf")
      set_tests_properties(native-typed-lines PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_typed_lines_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Hardware cursor in a window, on the main menu and in a skirmish: off,
      # the game draws its cursor; on, the system's pointer is the game's
      # cursor, standard output names each change of it and the window holds
      # no cursor. A gamepad's photo, a middle-click pan and the end screen
      # before its panel hide it, touch controls keep the game's cursor, and
      # a screen the system's pointer drives gets the system's arrow.
      set(oa_hardware_cursor_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/hardware-cursor")
      file(MAKE_DIRECTORY "${oa_hardware_cursor_dir}")
      add_test(NAME native-hardware-cursor COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-hardware-cursor
        --preferences-file "${oa_hardware_cursor_dir}/hardware-cursor.conf")
      set_tests_properties(native-hardware-cursor PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_hardware_cursor_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Hold to confirm: self-destruct, the order button and the surrender
      # question, on a skirmish. The setting starts off.
      set(oa_hold_confirm_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/hold-confirm")
      file(MAKE_DIRECTORY "${oa_hold_confirm_dir}")
      add_test(NAME native-hold-confirm COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-hold-confirm
        --snapshot "${oa_hold_confirm_dir}/hold-confirm.ppm"
        --preferences-file "${oa_hold_confirm_dir}/hold-confirm.conf")
      set_tests_properties(native-hold-confirm PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_hold_confirm_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The order wheel a held mouse button opens, on a skirmish: the cursor
      # follows the mouse while it is open, and one click ends it; a hold over
      # the keys overlay, Settings or a modal screen opens none. Touch
      # controls and the pad HUD stay off. The setting starts off.
      set(oa_order_wheel_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/order-wheel")
      file(MAKE_DIRECTORY "${oa_order_wheel_dir}")
      add_test(NAME native-order-wheel COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-order-wheel
        --snapshot "${oa_order_wheel_dir}/order-wheel.ppm"
        --preferences-file "${oa_order_wheel_dir}/order-wheel.conf")
      set_tests_properties(native-order-wheel PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_order_wheel_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # When the window loses focus on a skirmish: Pause single player holds
      # it while the window is away, minimised or in the background and lets
      # it go a moment after it is back, the player's own pause stays, the
      # focusing click gives no order, Keep playing plays on, and a game a
      # multiplayer session is open for never pauses.
      set(oa_away_pause_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/away-pause")
      file(MAKE_DIRECTORY "${oa_away_pause_dir}")
      add_test(NAME native-away-pause COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-away-pause
        --preferences-file "${oa_away_pause_dir}/away-pause.conf")
      set_tests_properties(native-away-pause PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_away_pause_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # With the request held, the frame hook keeps being called while the
      # window is inactive; released, the loop waits for an event.
      set(oa_inactive_loop_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/running-while-inactive")
      file(MAKE_DIRECTORY "${oa_inactive_loop_dir}")
      add_test(NAME native-running-while-inactive COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-running-while-inactive
        --preferences-file "${oa_inactive_loop_dir}/running-while-inactive.conf")
      set_tests_properties(native-running-while-inactive PROPERTIES TIMEOUT 300
        WORKING_DIRECTORY "${oa_inactive_loop_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # What the megamap (ui.megamap) draws: the map's own colours, only its
      # indestructible features by their pictures, no rectangle for the main
      # view and dark grey bars; then its clicks against the battlefield's in
      # both interface types: orders, selection, deselection, guard, an
      # armed command given and cancelled, and a patrol that gives a solar
      # collector selected beside the mover no order; the panels over it
      # (the exit menu and its questions, the save page, the unit info
      # panel) taking their own clicks and taps, and beside the in-game menu
      # a left click doing nothing and a right press acting as the
      # battlefield's; a drop of the selection on it closing the unit info
      # panel; and the touch controls' taps, double tap, order wheel, box and
      # building placement on it acting as the mouse's clicks there, never on
      # the battlefield under it; what it draws and does as the original
      # megamap does (the cursor, the dot colours the profile binds to the
      # player's settings file, read from it, a unit hit lately
      # blinking, shots, a box's colour and its B filter, also with B let go
      # in the same batch of events as the button, the unit panel's unit, the
      # unit taken where icons overlap and its weapon reach, an armed
      # building's footprint and the line build tool's row, an armed order
      # given on the press, the ground under a lifted icon, the orders with
      # the order-queue modifier, interceptor rings cut to the picture, the
      # team menu beside it, and with the modifier the weapon rings of only
      # the hovered unit and the unit whose ranges are shown, which every
      # selection change on the megamap drops, even beside the team menu);
      # a selection made on the battlefield or the megamap while the game is
      # paused showing its rings on the minimap at once; under a mod folder
      # whose profile turns the megamap on.
      set(oa_megamap_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/megamap-clicks")
      file(MAKE_DIRECTORY "${oa_megamap_check_dir}/mod")
      file(WRITE "${oa_megamap_check_dir}/mod/oamod.yaml"
        "oamod: 1\n"
        "id: megamap-clicks\n"
        "name: Megamap clicks\n"
        "version: \"1.0\"\n"
        "requires: {base: ta-3.1c, catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-06, packager: Open Annihilation}\n"
        "identity:\n"
        "  settings-file: megamap-clicks.ini\n"
        "hacks:\n"
        "  ui.megamap:\n"
        "    under-attack-flash: true\n"
        "  ui.selection-shortcuts: true\n"
        "  ui.build-tools: true\n"
        "settings:\n"
        "  ui.megamap.dot-colours:\n"
        "    ini:\n"
        "      - Preferences/Player1DotColors\n"
        "      - Preferences/Player2DotColors\n"
        "      - Preferences/Player3DotColors\n"
        "      - Preferences/Player4DotColors\n"
        "      - Preferences/Player5DotColors\n"
        "      - Preferences/Player6DotColors\n"
        "      - Preferences/Player7DotColors\n"
        "      - Preferences/Player8DotColors\n"
        "      - Preferences/Player9DotColors\n"
        "      - Preferences/Player10DotColors\n")
      # The player's own colours, every one but the seventh other than
      # 3.1c's.
      file(WRITE "${oa_megamap_check_dir}/mod/megamap-clicks.ini"
        "[Preferences]\n"
        "Player1DotColors=252\n"
        "Player2DotColors=249\n"
        "Player3DotColors=17\n"
        "Player4DotColors=250\n"
        "Player5DotColors=36\n"
        "Player6DotColors=218\n"
        "Player7DotColors=208\n"
        "Player8DotColors=67\n"
        "Player9DotColors=100\n"
        "Player10DotColors=210\n")
      add_test(NAME native-megamap-clicks COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-megamap-clicks
        --mod-dir "${oa_megamap_check_dir}/mod"
        --preferences-file "${oa_megamap_check_dir}/megamap-clicks.conf")
      set_tests_properties(native-megamap-clicks PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_megamap_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # Presses on the minimap (the radar) in both interface types, on a
      # skirmish of three with one ally: the cursor, the orders, the
      # selection, the armed command and the view for every armed command
      # and the default order over open ground, units' dots and wrecks on
      # mapped and unmapped ground, Shift, a press released over the
      # battlefield, a building placed by the battlefield's last site, and
      # the view moves the radar keeps.
      set(oa_radar_orders_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/radar-orders")
      file(MAKE_DIRECTORY "${oa_radar_orders_check_dir}")
      add_test(NAME native-radar-orders COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-radar-orders
        --preferences-file "${oa_radar_orders_check_dir}/radar-orders.conf")
      set_tests_properties(native-radar-orders PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_radar_orders_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # --check-touch-controls: the touch controls, driven by finger events through the
      # dispatcher, on a skirmish: taps, boxes, latches, the radial, the unit info
      # panel taking the finger, placement, the minimap, pinch and pan, the
      # lifecycle pause, and the tablet (1180x820) or
      # phone (852x393) layout; it writes touch-<case>.ppm snapshots for people.
      set(oa_touch_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/touch-controls")
      file(MAKE_DIRECTORY "${oa_touch_check_dir}")
      add_test(NAME native-touch-controls COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-touch-controls --resolution 1180x820
        --preferences-file "${oa_touch_check_dir}/touch-controls.conf")
      set_tests_properties(native-touch-controls PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_touch_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same for the phone layout, on a window of an iPhone's size.
      set(oa_touch_phone_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/touch-controls-phone")
      file(MAKE_DIRECTORY "${oa_touch_phone_check_dir}")
      add_test(NAME native-touch-controls-phone COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-touch-controls --resolution 852x393
        --preferences-file "${oa_touch_phone_check_dir}/touch-controls-phone.conf")
      set_tests_properties(native-touch-controls-phone PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_touch_phone_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The Simplified Chinese test fixture, in each check's player folder,
      # before the checks that show that language. The face is never copied
      # beside the game.
      add_test(NAME language-fixture-pack COMMAND ${CMAKE_COMMAND}
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/src/data/languages/tests/fixture-packs/zh-Hans
        -DFONT=${OA_TEXT_FONT_TESTS_DIR}/NotoSansCJKsc-Bold-Fixture.otf
        "-DDESTINATIONS=${oa_language_switch_check_dir}/Open Annihilation;${oa_pointer_check_dir}/Open Annihilation;${oa_touch_check_dir}/Open Annihilation;${oa_touch_phone_check_dir}/Open Annihilation;${oa_text_fit_check_dir}/Open Annihilation;${oa_text_fit_language_check_dir}/Open Annihilation;${oa_text_fit_modern_check_dir}/Open Annihilation;${oa_text_fit_language_modern_check_dir}/Open Annihilation;${oa_match_dialogs_language_check_dir}/Open Annihilation"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/install_fixture_pack.cmake)
      set_tests_properties(language-fixture-pack PROPERTIES
        FIXTURES_SETUP language-fixture-pack TIMEOUT 30)
      set_tests_properties(native-language-switch native-pointer-interfaces
        native-touch-controls native-touch-controls-phone native-text-fit native-text-fit-language
        native-text-fit-modern native-text-fit-language-modern native-match-dialogs-language
        PROPERTIES FIXTURES_REQUIRED language-fixture-pack)
      # --check-pad-controls: the gamepad controls, driven through the event
      # path by SDL virtual pads imitating a Steam Deck and an Xbox pad, on a
      # skirmish at the Deck's screen size (docs/controllers.md).
      set(oa_pad_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/pad-controls")
      file(MAKE_DIRECTORY "${oa_pad_check_dir}")
      add_test(NAME native-pad-controls COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-pad-controls --resolution 1280x800
        --preferences-file "${oa_pad_check_dir}/pad-controls.conf")
      set_tests_properties(native-pad-controls PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_pad_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      # The same with touch controls on, as an iPhone and an iPad always
      # have them, at their sizes: the touch controls with the pad's badges,
      # and on the phone layout the build ring for the side panel's buttons.
      foreach(oa_pad_touch IN ITEMS "phone;874x402" "tablet;1180x820")
        list(GET oa_pad_touch 0 oa_pad_touch_name)
        list(GET oa_pad_touch 1 oa_pad_touch_size)
        set(oa_pad_touch_dir
          "${CMAKE_CURRENT_BINARY_DIR}/native-checks/pad-controls-touch-${oa_pad_touch_name}")
        file(MAKE_DIRECTORY "${oa_pad_touch_dir}")
        add_test(NAME native-pad-controls-touch-${oa_pad_touch_name} COMMAND oa-game
          --game-dir "${OA_GAME_DIR}" --skip-intro --mute --check-pad-controls --touch-controls
          --resolution ${oa_pad_touch_size}
          --preferences-file "${oa_pad_touch_dir}/pad-controls.conf")
        set_tests_properties(native-pad-controls-touch-${oa_pad_touch_name} PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_pad_touch_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
      endforeach()
      # --check-multiplayer-menu: MULTI clicked through SDL input opens the
      # multiplayer screens, which network play's check walks. Scribbled
      # frees turn a focus handed back to a closed window into a fault.
      set(oa_multiplayer_check_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/multiplayer-menu")
      file(MAKE_DIRECTORY "${oa_multiplayer_check_dir}")
      add_test(NAME native-multiplayer-menu COMMAND oa-game --game-dir "${OA_GAME_DIR}"
        --skip-intro --mute --check-multiplayer-menu
        --preferences-file "${oa_multiplayer_check_dir}/multiplayer-menu.conf")
      set_tests_properties(native-multiplayer-menu PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        WORKING_DIRECTORY "${oa_multiplayer_check_dir}"
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;MallocScribble=1")
      find_package(Python3 COMPONENTS Interpreter QUIET)
      if(Python3_Interpreter_FOUND)
        add_test(NAME native-enhanced-mode COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_enhanced_mode.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}")
        set_tests_properties(native-enhanced-mode PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        add_test(NAME native-battle-benchmark COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_battle_benchmark.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-battle-benchmark PROPERTIES TIMEOUT 1200)
        add_test(NAME native-saveload COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_saveload.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-saveload PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A skirmish under a mod that raises weapon types or sides saves and
        # loads under that mod, and is refused without it
        # (tools/check_native_saveload_limits.py).
        add_test(NAME native-saveload-limits COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_saveload_limits.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-wide"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-saveload-limits PROPERTIES
          FIXTURES_REQUIRED limits-fixture
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        # A headless skirmish seats a remembered brain, the default brain, or
        # the built-in player, and writes no seats key when none was named
        # (tools/check_native_brain_seats.py).
        add_test(NAME native-brain-seats COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_seats.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-seats PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        # PrintWeights writes a seated brain's report, and ReloadAIProfiles
        # calls its start again. With no brain, both files are today's report
        # (tools/check_native_brain_console.py).
        add_test(NAME native-brain-console COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_console.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-console PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        # A skirmish saved with mutators loads with those mutators, refuses a
        # missing one by name, and a save without them loads with none
        # (tools/check_native_saveload_mutators.py).
        add_test(NAME native-saveload-mutators COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_saveload_mutators.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-saveload-mutators PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        # --check-game-files: the Game files screen driven through its routes
        # by taps and keys, over a subset of OA_GAME_DIR linked into a work
        # folder, writing game-files-<variant>-<nn>-<step>-*.png pictures for
        # people (tools/check_native_game_files.py, docs/game-files.md). The
        # -resume and -manage-next-start halves reuse the work folder their
        # first halves leave.
        set(oa_game_files_variants folder phone demo copy-yourself stop resume not-game short-space
          manage manage-next-start)
        foreach(variant IN LISTS oa_game_files_variants)
          if(variant STREQUAL "folder")
            set(oa_game_files_test native-game-files)
          else()
            set(oa_game_files_test native-game-files-${variant})
          endif()
          set(oa_game_files_work ${variant})
          set(oa_game_files_extra "")
          if(variant STREQUAL "resume")
            set(oa_game_files_work stop)
            list(APPEND oa_game_files_extra --keep-work)
          elseif(variant STREQUAL "manage-next-start")
            set(oa_game_files_work manage)
            list(APPEND oa_game_files_extra --keep-work)
          elseif(variant STREQUAL "phone")
            list(APPEND oa_game_files_extra --resolution 852x393)
          elseif(variant STREQUAL "demo")
            list(APPEND oa_game_files_extra "--demo-installer=${OA_DEMO_INSTALLER}")
          endif()
          add_test(NAME ${oa_game_files_test} COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_game_files.py"
            --game $<TARGET_FILE:oa-game>
            --work "${CMAKE_CURRENT_BINARY_DIR}/native-checks/game-files-${oa_game_files_work}"
            --variant ${variant} --game-dir "${OA_GAME_DIR}" --skip-code ${OA_GAME_DATA_SKIP_CODE}
            ${oa_game_files_extra})
          set_tests_properties(${oa_game_files_test} PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
            PASS_REGULAR_EXPRESSION "game-files check: .*: passed")
          oa_game_data_tests(${oa_game_files_test})
        endforeach()
        oa_demo_installer_tests(native-game-files-demo)
        set_tests_properties(native-game-files-stop PROPERTIES FIXTURES_SETUP game-files-stop)
        set_tests_properties(native-game-files-resume PROPERTIES FIXTURES_REQUIRED game-files-stop)
        set_tests_properties(native-game-files-manage PROPERTIES FIXTURES_SETUP game-files-manage)
        set_tests_properties(native-game-files-manage-next-start PROPERTIES
          FIXTURES_REQUIRED game-files-manage)
        # The game's start on the dummy video driver, with no render driver
        # named: SDL's walk ends on its software renderer, which has no
        # adapter and no texture limit, and the start-up line names it, its
        # video driver and the standard tier, word for word, and the start
        # ends with status 0.
        add_test(NAME native-renderer-report COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_renderer_report.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-renderer-report PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The walk of SDL's render drivers in the game's log, on the dummy
        # video driver: with no render driver named, every driver before
        # SDL's software renderer refuses, each logged once with its reason
        # before the start-up line, and the start ends on software; with
        # SDL_RENDER_DRIVER=software no driver is walked; with a driver
        # named that does not exist the start fails as it always has.
        add_test(NAME native-renderer-walk COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_renderer_walk.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-renderer-walk PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The headless menu, match, composed-frame, message log, speed and
        # build placement checks, from fresh preferences each run; among
        # them the wheel's zoom about the pointer and within each Maximum
        # zoom out and Maximum zoom in choice, out to the whole map and back.
        # One test for each group of the check (--check-navigation GROUP),
        # which stands alone: the menus' screens and a skirmish's first
        # orders; a builder's orders and the match's panels; a skirmish's
        # outcomes; the zoom and its limits on the game's own screen; the
        # zoom's limits on each larger window; and a campaign.
        set(oa_navigation_groups screens orders outcomes zoom zoom-1366x768 zoom-1920x1080
          zoom-2560x1440 campaign)
        foreach(oa_navigation_group IN LISTS oa_navigation_groups)
          add_test(NAME native-navigation-${oa_navigation_group} COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_navigation.py"
            --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
            --group ${oa_navigation_group})
          set_tests_properties(native-navigation-${oa_navigation_group} PROPERTIES
            TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        endforeach()
        # The four effects at 100% through the standard tier's composition,
        # which a named preferences file otherwise reads as 0%.
        add_test(NAME native-navigation-zoom-effects COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_navigation.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --group zoom --effects 100)
        set_tests_properties(native-navigation-zoom-effects PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A large battlefield eased out and back three times with the model
        # picture limited to 8 MiB, then back at the main menu. The budget is
        # the test's own; a replaced environment has to name the dummy drivers too.
        set(oa_zoom_memory_dir "${CMAKE_CURRENT_BINARY_DIR}/native-checks/G98-zoom-memory")
        file(MAKE_DIRECTORY "${oa_zoom_memory_dir}")
        add_test(NAME native-zoom-memory COMMAND oa-game --game-dir "${OA_GAME_DIR}"
          --skip-intro --mute --headless-check --check-zoom-memory --resolution 1920x1080
          --user-folder "${oa_zoom_memory_dir}/user"
          --preferences-file "${oa_zoom_memory_dir}/preferences.conf")
        set_tests_properties(native-zoom-memory PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          WORKING_DIRECTORY "${oa_zoom_memory_dir}"
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;OA_RENDERED_UNITS_BUDGET=8388608"
          PASS_REGULAR_EXPRESSION "zoom memory check: main menu")
        oa_game_data_tests(native-zoom-memory)
        # --trace-digest streams of seeded headless skirmishes repeat byte
        # for byte and follow the trace stream layout.
        add_test(NAME native-trace COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_trace.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-trace PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A mod whose profile raises weapon-types keeps ids up to that limit
        # and logs, once, each section the limit leaves out.
        add_test(NAME native-limits-weapon-table COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_weapon_table.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --fixture-dir "${CMAKE_BINARY_DIR}/limits-fixture"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-limits-weapon-table PROPERTIES
          FIXTURES_REQUIRED limits-fixture
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A unit armed past 255 fires that weapon at a unit and a feature.
        # Two seeded runs print the same lines and the same trace.
        add_test(NAME native-limits-weapon-fire COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_weapon_fire.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-wide"
          --type RIDGEW300 --weapon 300
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-limits-weapon-fire PROPERTIES
          FIXTURES_REQUIRED limits-fixture
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --brain-shadow seats a brain beside every computer seat. The inert
        # leg plays the trace skirmish with and without a shadow.
        add_test(NAME native-brain-shadow COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_shadow.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-shadow PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Classic beside the built-in player, every section, three skirmishes
        # and a load of the four-player skirmish.
        add_test(NAME native-brain-shadow-classic COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_shadow.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --brain "${PROJECT_SOURCE_DIR}/brains/classic"
          classic)
        set_tests_properties(native-brain-shadow-classic PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --stage places units and asks for stockpiled rounds in a headless
        # skirmish, which plays to the same digest each time, and stops at a
        # line naming a type the game lacks.
        add_test(NAME native-stage COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_stage.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-stage PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A stage's formation lines place 20,000 units of a headless skirmish
        # where the place lines a generator writes for them place them: the
        # same digest and the same units at every tick.
        add_test(NAME native-stage-formation COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_stage_formation.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-stage-formation PROPERTIES TIMEOUT 1200)
        # Enhanced Mode takes ground units round a block of parked units and
        # keeps a patrol going, on Lava Highground.
        add_test(NAME native-enhanced-paths COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_enhanced_paths.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-enhanced-paths PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --bench plays the frame bench's battle (tools/bench) in the window
        # for a few seconds and prints its lines, each well formed and in
        # order, with every stage timer under its name; with its timers off
        # it prints none, and a view file it cannot read stops it at the line.
        add_test(NAME native-bench COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_bench.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-bench PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --benchmark-suite plays the Quick suite's short check runs, each in a
        # child process of the game, and a ticks scene and the classic view,
        # and writes result schema 1, which tools/bench/suite_result.py reads.
        add_test(NAME native-benchmark-suite COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_benchmark_suite.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-benchmark-suite PROPERTIES TIMEOUT 1800)
        # --replay-index writes a recorded loopback game's index: twice the
        # same bytes, a length equal to the last tick --play-demo reaches, and
        # for a copy cut at half its packets, a replay that ended cut on a
        # tick before the end.
        add_test(NAME native-replay-index COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replay_index.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replay-index PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --check-replay-import copies a .oademo and a .tad into
        # Recordings/Imported and selects each, copies nothing the second
        # time, leaves sector 6 out of the .tad, and refuses a damaged file
        # with its sentence. The check clears that folder as it starts.
        add_test(NAME native-replays-import COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replay_import.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replays-import PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --replay-keyframe-check takes a keyframe of a recorded loopback
        # game's replay at the start, in the middle and near the end, plays
        # 3,000 ticks, restores it and plays them again: both runs end on the
        # same digest and the same state, and the replay still ends on the
        # digest the plain replay ends on.
        add_test(NAME native-replay-keyframes COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replay_keyframes.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replay-keyframes PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --replay-seek jumps back and forward in a recorded loopback game,
        # and --replay-speed 16 plays one through: each ends on the digest
        # the plain replay ends on, and the check passes a second time.
        add_test(NAME native-replay-seek COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replay_seek.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replay-seek PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Buildings created by name on the chat line stand on their build
        # grid at their yard's height: a shipyard floats its waterline below
        # the sea, a solar collector on a hill stands on its lowest corner.
        add_test(NAME native-spawn-heights COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_spawn_heights.py"
          --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-spawn-heights PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The trace skirmish, the stage and the director render, each played
        # again with Classic in the computer seat. The director's pass and
        # fail lines are the pinned render's.
        add_test(NAME native-classic-trace COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_classic_swap.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --brain "${PROJECT_SOURCE_DIR}/brains/classic"
          trace)
        set_tests_properties(native-classic-trace PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        add_test(NAME native-classic-stage COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_classic_swap.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --brain "${PROJECT_SOURCE_DIR}/brains/classic"
          stage)
        set_tests_properties(native-classic-stage PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        add_test(NAME native-classic-director-render COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_classic_swap.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --brain "${PROJECT_SOURCE_DIR}/brains/classic"
          --director-hash "${oa_director_render_hashes}"
          director)
        set_tests_properties(native-classic-director-render PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          PASS_REGULAR_EXPRESSION "${oa_director_render_hashes}"
          FAIL_REGULAR_EXPRESSION "director render check:")
        # --brain-match plays two computer seats, reports the same lines twice,
        # and refuses a map or a brain it cannot seat.
        add_test(NAME native-brain-match COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_match.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-match PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --world-shots writes a picture of the whole map on the spacing and
        # at the last tick, at the scale asked, with its index, and leaves
        # the match's report as it is without the option, and the report and
        # match export of a match that fights.
        add_test(NAME native-world-shots COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_world_shots.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-world-shots PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --brain-sides seats a brain match's players on the sides it names:
        # left out and 0,1 play alike, swapped and shared sides play, a side
        # the game lacks is refused, and a mod's third side plays
        # (tools/check_native_brain_sides.py).
        add_test(NAME native-brain-sides COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_sides.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --sides-fixture "${CMAKE_BINARY_DIR}/limits-fixture/ridge-sides"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-sides PROPERTIES
          FIXTURES_REQUIRED limits-fixture
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --brain-lab plays 2 and 10 computer seats headless, reports the same
        # lines twice, ends at a time limit, refuses a missing map, a missing
        # brain and bad setups, and starts in a window; --check-brain-lab
        # starts one from the Library's Brains tab and watches it.
        add_test(NAME native-brain-lab COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_lab.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-lab PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --brain-record names a built-in Brain Lab seat's own level, and
        # --brain-turn-times adds one turn line per seat per turn without
        # moving the digest or the rest of the record.
        add_test(NAME native-brain-turn-times COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_turn_times.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-turn-times PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A skirmish a Lua brain played, recorded as a .oademo and a .tad, is
        # watched through the Library with that brain the same, changed, gone or
        # still remembered on its seat. A ten-player one is refused, saying why.
        add_test(NAME native-replay-brain-watch COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replay_brain_watch.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replay-brain-watch PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --brain-trace and --brain-record write the same files twice, and the
        # same report and trace stream as a run that writes neither.
        add_test(NAME native-brain-logs COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_brain_logs.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-brain-logs PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Replay brains watch both players of fixture recording 720 for 3,000
        # ticks, from a folder and from a .oabrain, and the playback prints
        # what it prints without them; the record holds both replay seats' grids
        # and results. Without the recording in OA_REPLAY_FIXTURES it skips.
        set(oa_replay_brain_playback_recording "")
        if(IS_ABSOLUTE "${OA_REPLAY_FIXTURES}" AND EXISTS "${oa_photo_replay_fixture}")
          set(oa_replay_brain_playback_recording --recording "${oa_photo_replay_fixture}")
        endif()
        # 14444 and 13986 are fixed-start archive recordings. The check plays
        # each opening when the file and a mod folder sit beside the fixture.
        # A mod folder is a directory there that holds oamod.yaml. Without one
        # the fixed part is left out, and the fixture still runs. 13986's
        # commanders are not in slot order.
        set(oa_replay_brain_fixed_args "")
        set(oa_replay_fixed_mod "")
        if(IS_ABSOLUTE "${OA_REPLAY_FIXTURES}")
          file(GLOB oa_replay_fixed_candidates LIST_DIRECTORIES true "${OA_REPLAY_FIXTURES}/*")
          foreach(oa_replay_fixed_candidate ${oa_replay_fixed_candidates})
            if(IS_DIRECTORY "${oa_replay_fixed_candidate}" AND
                EXISTS "${oa_replay_fixed_candidate}/oamod.yaml")
              set(oa_replay_fixed_mod "${oa_replay_fixed_candidate}")
              break()
            endif()
          endforeach()
        endif()
        if(NOT oa_replay_fixed_mod STREQUAL "")
          foreach(oa_replay_fixed_name 14444.ted 13986.ted)
            if(EXISTS "${OA_REPLAY_FIXTURES}/${oa_replay_fixed_name}")
              list(APPEND oa_replay_brain_fixed_args
                --fixed-recording "${OA_REPLAY_FIXTURES}/${oa_replay_fixed_name}")
            endif()
          endforeach()
          if(oa_replay_brain_fixed_args)
            list(APPEND oa_replay_brain_fixed_args --fixed-mod-dir "${oa_replay_fixed_mod}")
          endif()
          file(GLOB oa_replay_fixed_map_candidates LIST_DIRECTORIES true "${OA_REPLAY_FIXTURES}/*")
          foreach(oa_replay_fixed_map ${oa_replay_fixed_map_candidates})
            if(IS_DIRECTORY "${oa_replay_fixed_map}" AND EXISTS "${oa_replay_fixed_map}/oamap.yaml")
              list(APPEND oa_replay_brain_fixed_args --fixed-maps "${oa_replay_fixed_map}")
            endif()
          endforeach()
        endif()
        add_test(NAME native-replay-brain-playback COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_replay_brain_playback.py"
          --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}" ${oa_replay_brain_playback_recording}
          ${oa_replay_brain_fixed_args}
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-replay-brain-playback PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE 77)
        # --order-log of two built-in seats writes the same file twice, with
        # orders from both seats, and the same digest as a run without it.
        add_test(NAME native-order-log COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_order_log.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-order-log PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --minimap-movie and --minimap-track leave a brain match, its replay
        # and a loaded game as they play without them, and the movie shows a
        # commander's walk and its death where the track places them.
        add_test(NAME native-minimap-movie COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_minimap_movie.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-minimap-movie PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A stage's lines timed for later ticks place units, move a group,
        # send one on patrol and set one on another's nearest units, and stop
        # at a line that does not read; a director script that names the
        # stage renders it with its stills, drawing the same frames twice.
        add_test(NAME native-stage-render COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_stage_render.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-stage-render PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The stage's render made into videos by the installed ffmpeg, which
        # hold every frame and sound; skipped where there is none.
        if(OA_PROCESS_SPAWNING)
          add_test(NAME native-stage-render-video COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_stage_render.py" --video
            --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
          set_tests_properties(native-stage-render-video PROPERTIES
            TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE 77)
        endif()
        # A staged ten-player battle in each colour-vision mode: each player's
        # anchor colour is on that player's units and on the minimap dot.
        add_test(NAME native-colour-vision COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_colour_vision.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-colour-vision PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A staged ten-player battle with shape cues on: a marker sits on each
        # minimap dot and on the selected unit, and the other units stay bare.
        add_test(NAME native-shape-cues COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_shape_cues.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-shape-cues PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The water effects on the graphics card's Full tier, in the classic
        # and the turned view: a lava world's shore, with a kbot walking its
        # edge and shells landing in the lava, draws the same with them at
        # 100% as at 0%, and a water map's shore differs in every frame.
        # SDL's GPU renderer needs the system's own video driver; where it
        # cannot be made the check skips.
        add_test(NAME native-lava-water-effects COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_lava_water_effects.py"
          --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-lava-water-effects PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE 77)
        # A block of fighters and a row of kbots, each moved to one point as
        # a group, keep their shape: the fighters land each on its own site
        # around the point, the row's middle kbots reach their own points and
        # its ends, out of the group's reach, go to the point.
        add_test(NAME native-group-orders COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_group_orders.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-group-orders PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Damaged gunships beside air repair pads: the pointer shows the pad
        # cursor with Move armed, Move and a right press land them and the
        # pads repair them, a patrolling one breaks off for a pad once its
        # owner's pad list holds it, and an idle one stays where it is.
        add_test(NAME native-air-pads COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_air_pads.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-air-pads PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Ten damaged stealth fighters all waiting for one Core repair pad go
        # to two pads placed beside it later, where they are repaired.
        add_test(NAME native-air-pad-choice COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_air_pad_choice.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-air-pad-choice PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Resurrection kbots raise the wrecks of air repair pads and of smaller
        # units beside them, and repair each unit they raise to full health,
        # those that stand off a corner of it, out of their reach, among them.
        # Game data without the Necro skips the check.
        add_test(NAME native-resurrect-repair COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_resurrect_repair.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-resurrect-repair PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE 77)
        # A mod whose geothermal plants build an upgrade on their pad, carry
        # it there and set it down: each upgrade takes its default mission,
        # SelfDestructFG, once set down and is gone, and each plant stands on
        # armoured and switched on. OA_PLANT_UPGRADE_MOD_DIR names the mod's
        # folder, from the environment variable of that name or
        # -DOA_PLANT_UPGRADE_MOD_DIR=PATH; without it the check is skipped.
        set(OA_PLANT_UPGRADE_MOD_DIR "$ENV{OA_PLANT_UPGRADE_MOD_DIR}" CACHE PATH
          "Folder of a mod whose geothermal plants take in an upgrade they build (native-plant-upgrade)")
        if(OA_PLANT_UPGRADE_MOD_DIR STREQUAL "" AND NOT "$ENV{OA_PLANT_UPGRADE_MOD_DIR}" STREQUAL "")
          set_property(CACHE OA_PLANT_UPGRADE_MOD_DIR PROPERTY VALUE "$ENV{OA_PLANT_UPGRADE_MOD_DIR}")
        endif()
        add_test(NAME native-plant-upgrade COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_plant_upgrade.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          "--mod-dir=${OA_PLANT_UPGRADE_MOD_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-plant-upgrade PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE 77)
        # A mod whose Big Bertha and air repair pad take in the upgrades they
        # build through the compatibility shims that correct their scripts
        # (docs/mods/compatibility-shims.md): each upgrade is carried by its
        # unit to the end and the Bertha becomes the Vulcan.
        # OA_CONTENT_SHIMS_MOD_DIR names the mod's folder, from the
        # environment variable of that name or -DOA_CONTENT_SHIMS_MOD_DIR=PATH;
        # without it the check is skipped.
        set(OA_CONTENT_SHIMS_MOD_DIR "$ENV{OA_CONTENT_SHIMS_MOD_DIR}" CACHE PATH
          "Folder of the mod whose Arm upgrades the compatibility shims correct (native-content-shims)")
        if(OA_CONTENT_SHIMS_MOD_DIR STREQUAL "" AND NOT "$ENV{OA_CONTENT_SHIMS_MOD_DIR}" STREQUAL "")
          set_property(CACHE OA_CONTENT_SHIMS_MOD_DIR PROPERTY VALUE "$ENV{OA_CONTENT_SHIMS_MOD_DIR}")
        endif()
        add_test(NAME native-content-shims COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_content_shims.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          "--mod-dir=${OA_CONTENT_SHIMS_MOD_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-content-shims PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE 77)
        # An advanced construction kbot guarding an advanced kbot lab helps it
        # build each of three Mortys, though its StartBuilding for one of them
        # finds all its script threads busy, and goes back to guarding the lab.
        add_test(NAME native-guard-assist COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_guard_assist.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-guard-assist PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Standard hacks in the running game: one staged scene each, played
        # off and on from the same seed. Off must play as 3.1c does and on as
        # the hack's page says (docs/mods/hack-checks.md).
        add_test(NAME native-hacks COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_hacks.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-hacks PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Gunships past the map's edge: at View past the map's edge 50% a
        # click where one is drawn selects it, and a box dragged from past
        # the edge selects them with the aircraft near it on the map; at Off
        # the view stays on the map and the box selects those on it alone.
        # The simulation is the same in every run.
        add_test(NAME native-off-map-selection COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_off_map_selection.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-off-map-selection PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A commander far faster than any stock unit (42 pixels a tick, as
        # seven stacked commander mutators leave it) arrives where it is
        # sent, east, in five other directions and round a wall, without
        # oscillating over the point, and a build queued behind its move is
        # finished. With the same values from a mod's unit file and no
        # mutator, it steps past its point as 3.1c's steering makes it.
        add_test(NAME native-fast-commanders COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_fast_commanders.py"
          --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}"
          --packages "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-fast-commanders PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The Open Annihilation settings leave the game as it plays without
        # them: the seeded skirmish, drawn, writes the same trace stream and
        # last frame with every key at its default as with no preferences,
        # and with Smooth motion Off at 30 frames a second;
        # the look and input settings and every enhanced anti-aliasing level
        # leave its world alone; Pathfinding cycles at 2x and a unit limit of
        # 500 repeat; and the director render keeps its pinned frames and
        # sound at every default and at 16x anti-aliasing.
        add_test(NAME native-engine-settings-determinism COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_engine_settings.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --director-hashes "${oa_director_render_hashes}")
        set_tests_properties(native-engine-settings-determinism PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The seeded headless skirmish, its army marching, played through
        # the match clock and drawn every frame at 30, 60, 120 and 144
        # frames a second writes one trace stream and reaches one world
        # digest; at 120 the scrolled camera moves the same distance every
        # frame, each frame shows a quarter of a tick more, and a marching
        # unit drawn between ticks moves on nearly every frame, none carrying
        # more than half the most it moves in a tick; a camera tracking the
        # unit keeps it at one place of the screen on every frame; at 120 with
        # Smooth motion Off it writes the same trace stream and reaches the
        # same digest, no frame drawn between ticks, the camera scrolled as
        # evenly and the unit drawn where each tick holds it; and from a
        # clock just before 2^32 milliseconds the match steps on through the
        # turn of the clock's reading to 0, at 30 frames a second each frame
        # running a tick but the first past it.
        # The kit's focus ring on the original menus. It is absent when a
        # screen opens, present around the focused control after Tab, gone
        # after the pointer moves, and present at open when Always show
        # focus is on. Each run starts from its own preferences.
        add_test(NAME native-focus-ring COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_focus_ring.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-focus-ring PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The Options pages from the menus and in a skirmish: the open tab
        # shows pressed, and a merged page's buttons are drawn plain, never
        # lit by the colour its file gives them. Each page is shot.
        add_test(NAME native-options-pages COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_options_pages.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
          --pictures "${CMAKE_CURRENT_BINARY_DIR}/native-checks/options-pages")
        set_tests_properties(native-options-pages PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Undo Changes puts back each setting of every Options page, from the
        # menus and in a skirmish; the Music page with and without music files
        # and with CD Music on and off, and without them it says NO DISC in
        # every mode.
        add_test(NAME native-options-undo COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_options_undo.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-options-undo PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          PROCESSORS 4)
        # A battle's CD music as it is heard: it plays on behind the Tab bar,
        # stops only under the in-game menu, turns to battle music by real
        # time, and the menu's hum waits for the main menu after the end
        # screen. Its disc is made of two tones.
        add_test(NAME native-battle-music COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_battle_music.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-battle-music PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          PROCESSORS 2)
        # A host and a joiner, each a program of its own on the dummy drivers,
        # reach one TCP/IP room. By the keyboard alone the joiner gets ready,
        # picks a side and a colour, and the host starts. Each run writes its
        # own preferences, so a second run starts clean.
        add_test(NAME native-room-keys COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_room_keys.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-room-keys PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # First Return, Escape and the letters on each menu, then Tab and Return.
        add_test(NAME native-menu-keys COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_menu_keys.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-menu-keys PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          PROCESSORS 4)
        # Tab through the menus, Settings, the editors, a hosted room and the
        # in-game menu. The ring is hidden before the first key. Each launch
        # writes its own preferences, user folder and data folder.
        add_test(NAME native-keyboard-walk COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_keyboard_walk.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-keyboard-walk PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The in-game menu and the order buttons answer the keys the player
        # bound. One launch uses the defaults: Tab and Shift+Tab, an arrow,
        # Enter with the ring hidden, Escape, and a saved slider step, and a
        # held arrow pans the battlefield. Another launch rebinds next,
        # previous and the panel focus, and offers the team menu on Tab: the
        # rebound keys walk, Tab opens and closes that menu, and a held arrow
        # moves the ring without panning while another key bound to the same
        # pan still scrolls. Each launch starts from its own preferences.
        add_test(NAME native-match-panel-keys COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_match_panel_keys.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-match-panel-keys PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        add_test(NAME native-frame-rate COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_frame_rate.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-frame-rate PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The seeded skirmish's fight of 120 units writes one trace stream and
        # reaches one world digest whatever is drawn or heard: from any camera,
        # at any frame rate (10 leaves most ticks undrawn), drawn after every
        # tick, at any zoom and with enhanced anti-aliasing, however many of
        # its unit announcements the frames present.
        add_test(NAME native-sim-independent-of-drawing COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_sim_independent_of_drawing.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-sim-independent-of-drawing PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The seeded headless skirmish's fight drawn frame by frame with the
        # camera's scroll held, at zoom 1, 1.37 and 0.6, and a longer busy
        # fight (--busy-combat: missiles, nano particles, a loaded transport,
        # selection boxes), into its explosions, debris and fragments, with
        # enhanced anti-aliasing off, half its frames between ticks, and at
        # 4x, on 1, 2, 3, 4, 7 and 16 drawing
        # threads, which plan the units and draw the battlefield's units and
        # effects in as many bands of rows: every count plans the same draw
        # lists, draws the same frames and reaches the same world.
        add_test(NAME native-draw-threads COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_draw_threads.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-draw-threads PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Arm mission 9 (AC09) at medium, its commander left idle, is lost to
        # the two Pyros its script sends: defeat follows the commander's death
        # after the outcome countdown, with no failed tick.
        add_test(NAME native-campaign-defeat COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_campaign_defeat.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-campaign-defeat PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Core Contingency mission 6 (EXP1CC06) at medium: the scripted
        # factories hold their 'w' waits for 30 ticks a second and the
        # computer makes nothing before the first one ends.
        add_test(NAME native-campaign-waits COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_campaign_waits.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-campaign-waits PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The installation offers its movies and draws the same main menu
        # without its Data folder: the rules for data with no movies are the
        # demo's, not an installation's that keeps its movies on the disc.
        add_test(NAME native-menu-without-movies COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_menu_without_movies.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-menu-without-movies PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        # A window opened at a size, closed, and opened again at that size.
        # -d and --resolution win for that run and leave the saved place.
        add_test(NAME native-window-place COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_window_place.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-window-place PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
        # A mod folder whose Solar Collector script is not a COB the game
        # reads: the skirmish loads every unit type, says once that the unit
        # plays without a script, and plays on.
        add_test(NAME native-unreadable-unit-script COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_unreadable_script.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-unreadable-unit-script PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --mutator on a headless skirmish: no mutators, one package, a
        # number option, two packages in each order, a missing id, an
        # unknown option and a mutator whose script stops. Also
        # --no-mutators, a match that leaves no crash record and no
        # remembered set, a planted crash record, a campaign start the
        # mutators refuse, and the clash mode the preferences' default
        # gives a mutator whose manifest names none.
        add_test(NAME native-mutators-command-line COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_mutators.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --packages "${CMAKE_SOURCE_DIR}/tests/data/mutators/packages"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-mutators-command-line PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # --keys on the key table, an unknown id, --keys-reset over a layout
        # that is not installed, and one import of a stored build key that a
        # second run does not write again.
        add_test(NAME native-keys COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_keys.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --key-table "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/key-table/base.tsv"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-keys PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # A mod folder whose sides name commanders of their own, without the
        # commander flag, and bar colours of their own, with a third side that
        # draws CORE's panels: each side's HUD draws the panels its intgaf
        # names and its own section's bars, the skirmish starts with the
        # commanders, the death of one ends the game under the commander rule
        # and only then, the computer player builds with its commander, and
        # the network loopback and player records checks find them. In a
        # network game, a player giving every unit gives its commander too,
        # as its type is in no Commander category, and both machines agree.
        # One test for each part (--part), over a mod folder of its own: the
        # HUDs, the commander rule, the loopback, the give, and the player
        # records, which runs each group of the navigation check over the
        # mod as a test of its own.
        foreach(oa_side_commanders_part art rule loopback give)
          add_test(NAME native-side-commanders-${oa_side_commanders_part}
            COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_side_commanders.py"
            --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
            --game-dir "${OA_GAME_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
            --part ${oa_side_commanders_part})
          set_tests_properties(native-side-commanders-${oa_side_commanders_part} PROPERTIES
            TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        endforeach()
        foreach(oa_navigation_group IN LISTS oa_navigation_groups)
          add_test(NAME native-side-commanders-records-${oa_navigation_group}
            COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_side_commanders.py"
            --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
            --game-dir "${OA_GAME_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks"
            --part records --navigation-group ${oa_navigation_group})
          set_tests_properties(native-side-commanders-records-${oa_navigation_group} PROPERTIES
            TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        endforeach()
        # A mod folder whose sides name interface art and a font of their
        # own: each side's HUD draws the panels its intgaf names and the
        # numbers in the font it names, or in COMIX, unmeasured, when it
        # names none; an intgaf and a font the game data lacks are drawn as
        # none named; and SIDEDATA and the art it names held only in a
        # language's folders are drawn in that language alone.
        add_test(NAME native-side-panels COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_side_panels.py"
          --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-side-panels PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # The skirmish Side button over five sides and no profile: with the
        # installation's art, whose frames past CORE are WATCH and bare faces,
        # it offers ARM and CORE alone; with art that pictures SIDE3, it
        # offers that side too.
        add_test(NAME native-side-art COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_side_art.py"
          --native $<TARGET_FILE:oa-game> --oa-tool $<TARGET_FILE:oa-tool>
          --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-side-art PROPERTIES
          TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
        # Weapon ids past 255 and seven sides, made from the installed game
        # into the build tree so a later check can read real game data.
        # Nothing of the folders is committed. A second run writes the same
        # bytes, and --print-profile resolves each folder's limits.
        add_test(NAME limits-fixture COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_limits_fixture.py"
          --game-dir "${OA_GAME_DIR}" --oa-tool $<TARGET_FILE:oa-tool>
          --out "${CMAKE_BINARY_DIR}/limits-fixture")
        set_tests_properties(limits-fixture PROPERTIES
          FIXTURES_SETUP limits-fixture
          TIMEOUT 300)
        add_test(NAME app-brain-check-sides
          COMMAND oa-app-brain-check-test --data --sides-fixture
            "${CMAKE_BINARY_DIR}/limits-fixture/ridge-sides")
        oa_game_data_tests(app-brain-check-sides)
        set_tests_properties(app-brain-check-sides PROPERTIES
          FIXTURES_REQUIRED limits-fixture
          TIMEOUT 120)
        add_test(NAME limits-fixture-repeatable COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/make_limits_fixture.py"
          --game-dir "${OA_GAME_DIR}" --oa-tool $<TARGET_FILE:oa-tool>
          --verify "${CMAKE_BINARY_DIR}/limits-fixture")
        set_tests_properties(limits-fixture-repeatable PROPERTIES
          FIXTURES_REQUIRED limits-fixture
          TIMEOUT 300)
        foreach(oa_limits_profile wide sides)
          if(oa_limits_profile STREQUAL "wide")
            set(oa_limits_side_count 10)
            set(oa_limits_weapon_types 1024)
          else()
            set(oa_limits_side_count 7)
            set(oa_limits_weapon_types 256)
          endif()
          add_test(NAME native-limits-fixture-profile-${oa_limits_profile}
            COMMAND oa-game --print-profile
            --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-${oa_limits_profile}")
          set_tests_properties(native-limits-fixture-profile-${oa_limits_profile} PROPERTIES
            FIXTURES_REQUIRED limits-fixture
            TIMEOUT 60
            FAIL_REGULAR_EXPRESSION "(error|warning): "
            PASS_REGULAR_EXPRESSION
              "\"sides\": \\{[^}]*\"count\": ${oa_limits_side_count}[^}]*\\}.*\"weapon-types\": \\{[^}]*\"types\": ${oa_limits_weapon_types}[^}]*\\}")
        endforeach()
        # The game folder, the preferences file beside the saved games and a
        # mod folder more than 256 characters deep, and as deep as the system
        # opens, with a user name of 200 characters: the main menu opens and
        # a skirmish saves and loads back.
        add_test(NAME native-long-paths COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_long_paths.py"
          --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-long-paths PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        # A mod's copied install (OA_MOD_GAME_DIR) and the same files as a
        # mod folder over the game folder load the same unit types through
        # the layout of its profile among OA_MOD_PROFILES_DIR's, and never
        # look up a directory the profile renames by its base name.
        if(DEFINED OA_MOD_GAME_DIR AND DEFINED OA_MOD_PROFILES_DIR)
          add_test(NAME native-mod-layout-data COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_mod_layout.py"
            --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
            --mod-install "${OA_MOD_GAME_DIR}" --profiles "${OA_MOD_PROFILES_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
          set_tests_properties(native-mod-layout-data PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
            SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
          # Two machines in one process play a network game on that install
          # by its profile's network and recorder rules, end with equal
          # worlds, and every recording they made plays back.
          add_test(NAME native-mod-net-loopback COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_mod_loopback.py"
            --native $<TARGET_FILE:oa-game>
            --mod-install "${OA_MOD_GAME_DIR}" --profiles "${OA_MOD_PROFILES_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
          set_tests_properties(native-mod-net-loopback PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
            SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
          # Every unit that stockpiles on that install works its weapon page
          # by its profile, as native-stockpile-builds checks on the game.
          add_test(NAME native-mod-stockpile-builds COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_mod_stockpile.py"
            --native $<TARGET_FILE:oa-game>
            --mod-install "${OA_MOD_GAME_DIR}" --profiles "${OA_MOD_PROFILES_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
          set_tests_properties(native-mod-stockpile-builds PROPERTIES
            TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
          # The pages of a commander, a lab, a unit that builds nothing and one
          # that stockpiles on that install fit the side column by its
          # profile, as native-unit-pages checks on the game, drawn as authored
          # in a column narrowed as a whole to the profile's tallest page.
          add_test(NAME native-mod-unit-pages COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_mod_unit_pages.py"
            --native $<TARGET_FILE:oa-game>
            --mod-install "${OA_MOD_GAME_DIR}" --profiles "${OA_MOD_PROFILES_DIR}"
            --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
          set_tests_properties(native-mod-unit-pages PROPERTIES
            TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
        endif()
        # Arm mission 1 (AC01) played with --give-orders is won at the
        # Galactic Gate and goes on through the end screen into AC02; both
        # briefings are drawn in their background's palette and ARM's colours.
        add_test(NAME native-campaign-advance COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_campaign_advance.py"
          --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool> --game-dir "${OA_GAME_DIR}"
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        set_tests_properties(native-campaign-advance PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
      endif()
    else()
      message(STATUS "Native checks not added: OA_GAME_DIR names no installed game")
    endif()
    # oa-game started on the folder that holds the installer of the Total
    # Annihilation demo (1997) OA_DEMO_INSTALLER names unpacks its archive
    # into Games/totala-demo of the scratch player folder, with its record,
    # checks it, mounts it and opens the main menu with no dialog over it,
    # and on a second start checks and mounts it again; an earlier demo-1997
    # archive is copied from once. Skipped without an installer.
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      add_test(NAME native-demo-installer COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_demo_installer.py"
        --native $<TARGET_FILE:oa-game> --verifier $<TARGET_FILE:oa-demo-installer-test>
        --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
      # oa-game's own checks over the demo, started the same way: the
      # navigation check's notices, grayed-out entries and campaign, the
      # grayed-out save and load entries, the notice MULTI shows over data
      # with no multiplayer map, and the accelerated presentation on SDL's
      # software renderer taken as capable over the main menu and the first
      # Arm mission (--check-render-tiers --hardware-acceleration
      # --force-capable), which skips under 2 GiB of memory.
      set(oa_demo_game_checks navigation saved-games multiplayer-menu render-tiers)
      foreach(check IN LISTS oa_demo_game_checks)
        add_test(NAME native-demo-${check} COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_demo_installer.py"
          --native $<TARGET_FILE:oa-game> --check ${check}
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
      endforeach()
      list(TRANSFORM oa_demo_game_checks PREPEND native-demo- OUTPUT_VARIABLE oa_demo_native_tests)
      # The demo's last Arm mission, AC03, won at easy with --give-orders,
      # leaves its end screen through the ending for the main menu.
      add_test(NAME native-demo-campaign-ending COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_campaign_ending.py"
        --native $<TARGET_FILE:oa-game> --mission 2
        --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
      list(APPEND oa_demo_native_tests native-demo-campaign-ending)
      # Each of the demo's Arm missions, AC01 to AC03 (--mission 0 to 2),
      # starts from its briefing and plays without a failed tick, and a save
      # made inside each loads back into the same world and plays on.
      foreach(mission IN ITEMS 0 1 2)
        math(EXPR mission_number "${mission} + 1")
        add_test(NAME native-demo-mission-ac0${mission_number} COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_demo_missions.py"
          --native $<TARGET_FILE:oa-game> --check mission --mission ${mission}
          --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
        list(APPEND oa_demo_native_tests native-demo-mission-ac0${mission_number})
      endforeach()
      add_test(NAME native-demo-mission-saveload COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_demo_missions.py"
        --native $<TARGET_FILE:oa-game> --check saveload
        --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
      list(APPEND oa_demo_native_tests native-demo-mission-saveload)
      set_tests_properties(native-demo-installer ${oa_demo_native_tests} PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
      oa_demo_installer_tests(native-demo-installer ${oa_demo_native_tests})
    endif()
  endif()
endif()
if(OA_REQUIRE_GAME AND NOT TARGET oa-game)
  message(FATAL_ERROR "OA_REQUIRE_GAME is ON, but oa-game is not built: it needs OA_BUILD_PLATFORM=ON")
endif()
# The .tad format and the .oademo container. oa-tool's replay command links
# both, so they are added before tools/oa-tool. Their own dependencies are
# already added above.
add_subdirectory(src/totala/formats/tad)
add_subdirectory(src/totala/formats/oademo)
add_subdirectory(src/data/replays)
# The command library and its test live in tools/oa-tool. The executable stays
# here so the Windows DLL copy and the packaged notices still attach to it.
add_subdirectory(tools/oa-tool)
add_executable(oa-tool tools/oa-tool/main.cpp)
target_link_libraries(oa-tool PRIVATE oa-tool-commands oa-options)
# keys picture draws with the text fonts that sit beside the program.
oa_copy_text_fonts(oa-tool "$<TARGET_FILE_DIR:oa-tool>")
# The same version line as the game, so `oa-tool --version` matches
# `open-annihilation --version`. A build without the platform has no
# engine-build header, and the line names no commit.
target_include_directories(oa-tool PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/include")
target_compile_definitions(oa-tool PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
  "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")
if(TARGET oa-app-engine-build)
  # The commit the build wrote.
  add_dependencies(oa-tool oa-app-engine-build)
  target_include_directories(oa-tool PRIVATE "${oa_engine_build_dir}")
  if(TARGET oa-game-options-test)
    add_dependencies(oa-game-options-test oa-app-engine-build)
    target_include_directories(oa-game-options-test PRIVATE "${oa_engine_build_dir}")
    target_compile_definitions(oa-game-options-test PRIVATE
      "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
      "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")
  endif()
endif()
if(BUILD_TESTING)
  add_test(NAME tools-oa-tool-version COMMAND oa-tool --version)
  set_tests_properties(tools-oa-tool-version PROPERTIES
    PASS_REGULAR_EXPRESSION
      "^Open Annihilation [0-9]+\\.[0-9]+\\.[0-9]+(-[A-Za-z0-9.]+)? \\([a-z0-9._-]+ [A-Za-z0-9_]+, ([0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]|unknown)\\)\n?$"
    TIMEOUT 60)
  # A command's own --version (engine-feed write, mutator import) reaches the
  # command: only a first --version prints the version line.
  add_test(NAME tools-oa-tool-command-version COMMAND oa-tool engine-feed write --version 0.8.7)
  set_tests_properties(tools-oa-tool-command-version PROPERTIES
    PASS_REGULAR_EXPRESSION "engine-feed write: option '--date' needs a value"
    FAIL_REGULAR_EXPRESSION "Open Annihilation [0-9]"
    TIMEOUT 60)
endif()
# The update helper. Its library and tests are built with the platform.
# The program itself is built only where this build may start another program
# and may replace itself.
if(OA_BUILD_PLATFORM)
  add_subdirectory(tools/oa-update)
endif()
if(OA_BUILD_PLATFORM AND OA_PROCESS_SPAWNING AND OA_SELF_UPDATE)
  add_executable(oa-update tools/oa-update/main.cpp)
  target_link_libraries(oa-update PRIVATE oa-update-core oa-options SDL3::SDL3)
  # The same version line as the game. A build without the engine-build
  # header names no commit.
  target_include_directories(oa-update PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/include")
  target_compile_definitions(oa-update PRIVATE "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
    "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")
  if(TARGET oa-app-engine-build)
    add_dependencies(oa-update oa-app-engine-build)
    target_include_directories(oa-update PRIVATE "${oa_engine_build_dir}")
  endif()
  if(WIN32)
    # A Windows program, so starting it opens no console. Its manifest asks
    # to run as the player who started it: a name containing "update" would
    # otherwise be treated as an installer.
    set_target_properties(oa-update PROPERTIES WIN32_EXECUTABLE ON)
    set(oa_update_manifest "${CMAKE_CURRENT_SOURCE_DIR}/tools/oa-update/oa-update.manifest")
    if(MSVC)
      set(OA_UPDATE_MANIFEST_RESOURCE "")
      target_sources(oa-update PRIVATE "${oa_update_manifest}")
    else()
      set(OA_UPDATE_MANIFEST_RESOURCE "1 24 \"${oa_update_manifest}\"")
    endif()
    set(OA_WINDOWS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/branding/open-annihilation.ico")
    configure_file(tools/oa-update/oa-update.rc.in
      "${CMAKE_CURRENT_BINARY_DIR}/generated/oa-update.rc" @ONLY)
    target_sources(oa-update PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/oa-update.rc")
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/oa-update.rc" APPEND PROPERTY
      OBJECT_DEPENDS "${oa_update_manifest}")
  endif()
  # The helper is copied after both targets exist. oa_game_bundle runs earlier,
  # while this target does not. The bundle is signed after the notices, fonts
  # and catalogue are copied in, further down this file.
  if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND TARGET oa-game)
    add_dependencies(oa-game oa-update)
    set_property(TARGET oa-game APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:oa-update>")
    add_custom_command(TARGET oa-game POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:oa-update>"
        "$<TARGET_BUNDLE_CONTENT_DIR:oa-game>/MacOS/oa-update"
      VERBATIM)
  endif()
endif()
# The Steam Deck's artwork and files for the Steam Deck package.
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaSteamDeck.cmake")

if(OA_BUILD_PLATFORM)
  add_executable(oa-platform tools/platform-probe/platform_probe.cpp)
  target_link_libraries(oa-platform PRIVATE SDL3::SDL3 oa-options)
endif()

if(BUILD_TESTING)
  add_executable(oa-display-layout-test tests/display_layout_test.cpp)
  target_link_libraries(oa-display-layout-test PRIVATE oa-ui-display-layout)
  target_link_libraries(oa-display-layout-test PRIVATE oa-options)
  add_test(NAME display-layout COMMAND oa-display-layout-test)
  add_executable(oa-hpi-codec-test tests/hpi_codec_test.cpp)
  target_link_libraries(oa-hpi-codec-test PRIVATE oa-formats-sqsh)
  add_test(NAME hpi-codec COMMAND oa-hpi-codec-test)
  add_executable(oa-assets-test tests/assets_test.cpp)
  target_link_libraries(oa-assets-test PRIVATE oa-formats-hpi oa-base-bytes)
  add_test(NAME assets COMMAND oa-assets-test)
  set_tests_properties(hpi-codec assets PROPERTIES TIMEOUT 30)
  # The shared match fixture's projectile handle.
  add_executable(oa-projectile-handle-test tests/support/tests/projectile_handle_test.cpp)
  target_link_libraries(oa-projectile-handle-test PRIVATE oa-test-match oa-sim-weapon-execution oa-options)
  add_test(NAME projectile-handle COMMAND oa-projectile-handle-test)
  # The Kingdoms installation: data.hpi and IPData.hpi, each HPI version 2.
  # Without OA_KINGDOMS_GAME_DIR the test skips.
  add_executable(oa-kingdoms-install-test tests/support/tests/kingdoms_install_test.cpp)
  target_link_libraries(oa-kingdoms-install-test PRIVATE oa-test-game-data oa-formats-hpi oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-install-detect-data oa-kingdoms-install-test)
  set_tests_properties(kingdoms-install-detect-data PROPERTIES TIMEOUT 30)
  if(OA_BUILD_PLATFORM)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
      add_test(NAME platform-smoke COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_platform.py $<TARGET_FILE:oa-platform>)
      set_tests_properties(platform-smoke PROPERTIES TIMEOUT 60)
    endif()
  endif()
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    if(TARGET oa-update AND OA_SELF_CHECKS)
      add_test(NAME tools-oa-update-run COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_update_helper.py
        $<TARGET_FILE:oa-update> $<TARGET_FILE:oa-tool>)
      set_tests_properties(tools-oa-update-run PROPERTIES TIMEOUT 300)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_test(NAME tools-oa-update-launcher COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_update_launcher.py
        ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/open-annihilation-launcher.sh)
      set_tests_properties(tools-oa-update-launcher PROPERTIES TIMEOUT 60)
    endif()
    # A configure with self-update off builds oa-game and not oa-update, and
    # self-update on with process spawning off is refused. Configure only.
    # A Windows host skips, and so does a configure that cannot find the
    # running build's FreeType. Exit 77 is that skip.
    add_test(NAME cmake-self-update-off COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_self_update_off.py
      ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(cmake-self-update-off PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
    if(UNIX)
      find_program(OA_BASH_EXECUTABLE bash)
      if(OA_BASH_EXECUTABLE)
        add_test(NAME launcher COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_launcher.py)
      endif()
      # tools/release_macos.sh packages the built game as the macOS release
      # does, as the zip and the installer package, and checks both; the
      # test signs ad hoc, and sends nothing to Apple.
      if(APPLE AND OA_BASH_EXECUTABLE AND TARGET oa-game)
        add_test(NAME release-macos-package COMMAND ${OA_BASH_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/tools/release_macos.sh --app $<TARGET_BUNDLE_DIR:oa-game> --unsigned
          --out ${CMAKE_CURRENT_BINARY_DIR}/release-macos-package)
        set_tests_properties(release-macos-package PROPERTIES TIMEOUT 300)
      endif()
    endif()
    # The icons made from the Open Annihilation icon (tools/make_icons.py)
    # have the sizes the builds and the platforms want.
    add_test(NAME branding-icons COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_icons.py --check)
    set_tests_properties(branding-icons PROPERTIES TIMEOUT 60)
    # The macOS and iOS bundles declare the game's eight file types as its own and open each as
    # its owner, with the icon each system takes; the Windows uninstaller withdraws all eight and
    # iOS brings in the seven the game installs or adds (tools/check_bundle_file_types.py).
    add_test(NAME app-bundle-file-types COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_bundle_file_types.py
      ${CMAKE_CURRENT_SOURCE_DIR}/src/totala/app/Info.plist.in ${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/Info.plist.in)
    set_tests_properties(app-bundle-file-types PROPERTIES TIMEOUT 60)
    # The engine's sources keep to the style rules of tools/check_style.py
    # with exactly the counts per file that tools/style-baseline.json holds,
    # a baseline that may only shrink; the self-test plants a breach of every
    # rule in small trees and requires the check to find exactly those.
    add_test(NAME style-ratchet COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_style.py
      --root ${CMAKE_CURRENT_SOURCE_DIR})
    # A native check's preferences must not leave an online check at automatically
    # (tools/check_native_online.py). The copy's name is not check_native_*.py:
    # a command that names one of those is a native check and must be called
    # native-, and this check has to stay in the ordinary run.
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_online.py
      ${CMAKE_CURRENT_BINARY_DIR}/check_offline_launches.py COPYONLY)
    # The registered tests come from a listing ctest writes first, through
    # CMake (tools/write_test_listing.cmake), so the check also runs where its
    # Python cannot start ctest: Windows Python under Wine cannot start a
    # Linux ctest. A cross build's tests may start the game through a runner,
    # which the listing names before the game; the check reads the game there
    # too.
    set(oa_online_listing "${CMAKE_CURRENT_BINARY_DIR}/online-check/listing-$<CONFIG>.json")
    add_test(NAME check-native-online-listing COMMAND ${CMAKE_COMMAND}
      -DCTEST=${CMAKE_CTEST_COMMAND} -DBUILD=${CMAKE_CURRENT_BINARY_DIR} "-DCONFIG=$<CONFIG>"
      "-DOUT=${oa_online_listing}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/write_test_listing.cmake)
    add_test(NAME check-native-online COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_BINARY_DIR}/check_offline_launches.py
      --root ${CMAKE_CURRENT_SOURCE_DIR} --listing "${oa_online_listing}")
    set_tests_properties(check-native-online-listing PROPERTIES
      FIXTURES_SETUP online-check-listing TIMEOUT 120)
    set_tests_properties(check-native-online PROPERTIES FIXTURES_REQUIRED online-check-listing)
    add_test(NAME style-ratchet-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_style_test.py)
    set_tests_properties(style-ratchet style-ratchet-selftest PROPERTIES TIMEOUT 300)
    # The tables and records generated from the OAMOD registry
    # (tools/gen_mod_registry.py) are what the registry gives, and the
    # registry is consistent.
    add_test(NAME mod-registry-sync COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_mod_registry.py --check)
    add_test(NAME mod-registry-sync-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_mod_registry.py --self-test)
    set_tests_properties(mod-registry-sync mod-registry-sync-selftest PROPERTIES TIMEOUT 60)
    # The action table generated from the action registry
    # (tools/gen_input_actions.py) is what the registry gives, and the
    # registry is consistent.
    add_test(NAME input-actions-sync COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_input_actions.py --check)
    add_test(NAME input-actions-sync-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_input_actions.py --self-test)
    set_tests_properties(input-actions-sync input-actions-sync-selftest PROPERTIES TIMEOUT 60)
    # The homepage, tag and engine-requirement rules (tools/oamod_yaml.py)
    # agree with the table the C++ reader checks.
    add_test(NAME oamod-yaml-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/oamod_yaml.py --self-test)
    set_tests_properties(oamod-yaml-selftest PROPERTIES TIMEOUT 60)
    # The limits fixture's text edits, on text built into the tool, with no
    # game data (tools/make_limits_fixture.py).
    add_test(NAME limits-fixture-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_limits_fixture.py --self-test)
    set_tests_properties(limits-fixture-selftest PROPERTIES TIMEOUT 60)
    # The standard hack, limit and script extension pages in docs/mods, their
    # tables in the README and table 7.2 of the OAMOD standard hold what the
    # OAMOD registry gives (tools/gen_mod_docs.py), and the tool still keeps
    # prose and finds changed blocks in a small built-in registry.
    add_test(NAME mod-docs-sync COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_mod_docs.py --check)
    add_test(NAME mod-docs-sync-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_mod_docs.py --self-test)
    set_tests_properties(mod-docs-sync mod-docs-sync-selftest PROPERTIES TIMEOUT 60)
    # Relative links, anchors and repository paths in the engine's Markdown
    # files resolve (tools/check_links.py), and the check still finds what it
    # should in a small built-in tree.
    add_test(NAME doc-links COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_links.py
      --root ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME doc-links-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_links.py --self-test)
    set_tests_properties(doc-links doc-links-selftest PROPERTIES TIMEOUT 60)
    # Shared drawing, the OA layer and the shell name no game, and a game
    # makes no window, uses no graphics card and draws no OA screen itself
    # (tools/check_game_boundary.py); the self-test plants a breach of every
    # rule in small trees.
    add_test(NAME game-boundary COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_game_boundary.py --root ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME game-boundary-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_game_boundary.py --self-test)
    set_tests_properties(game-boundary game-boundary-selftest PROPERTIES TIMEOUT 240)
    # Narrowing and sign warnings on lines changed since a merge base
    # (tools/check_conversions.py). The self-test needs no compiler.
    add_test(NAME conversion-check-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_conversions.py --self-test)
    set_tests_properties(conversion-check-selftest PROPERTIES TIMEOUT 60)
    # The MCP server that drives the game through the automation endpoint
    # (tools/mcp/oa_mcp_server.py) answers MCP's requests and every kind of
    # tool against a stand-in endpoint.
    add_test(NAME mcp-server-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/mcp/oa_mcp_server.py --self-test)
    set_tests_properties(mcp-server-selftest PROPERTIES TIMEOUT 60)
    # Benchmark receipt and line-order checks run without installed game data.
    add_test(NAME native-bench-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_native_bench_test.py)
    set_tests_properties(native-bench-selftest PROPERTIES TIMEOUT 60)
    # The engine's C, C++ and Objective-C sources are laid out as
    # .clang-format says, by the clang-format release that
    # tools/format/requirements.txt pins (tools/format_sources.py, whose
    # --setup installs it under local/); without that release the check
    # skips.
    add_test(NAME format-check COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/format_sources.py
      --root ${CMAKE_CURRENT_SOURCE_DIR} --check)
    set_tests_properties(format-check PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
    # The live renderer's shaders, src/totala/app/renderer_live_shaders.inc, are
    # what tools/make_live_shaders.py makes from src/totala/app/shaders; without
    # its tools, at the versions the file records, the check skips.
    add_test(NAME live-shaders COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_live_shaders.py --check)
    set_tests_properties(live-shaders PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    # Every file of the engine states its copyright and licence: an SPDX
    # header, an annotation in REUSE.toml, or a licence text's own terms
    # (tools/spdx_headers.py).
    add_test(NAME licensing-check COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/spdx_headers.py
      --root ${CMAKE_CURRENT_SOURCE_DIR} --check)
    set_tests_properties(licensing-check PROPERTIES TIMEOUT 60)
    # The self-tests run each whole-tree tool on small cases whose results
    # are known.
    add_test(NAME fixed-width-rewrite-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/rewrite_fixed_width.py --self-test)
    add_test(NAME format-check-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/format_sources.py --self-test)
    add_test(NAME licensing-check-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/spdx_headers.py --self-test)
    # tools/bootstrap_sdl.py reads its command line as its help says: the
    # pinned releases, a release given with its SHA-256, the refusals, and
    # the folders each release builds in; and its SDL patches read and
    # apply (tools/sdl-patches/README.md). It downloads nothing.
    add_test(NAME sdl-bootstrap-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootstrap_sdl.py --self-test)
    # The macOS and iOS bootstraps reuse an installed SDL only when it
    # records this run's settings, its patches among them, so an SDL built
    # before a patch was added or changed is built again. They build and
    # download nothing.
    add_test(NAME macos-deps-bootstrap-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootstrap_macos_deps.py --self-test)
    add_test(NAME ios-deps-bootstrap-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/tools/bootstrap_ios_deps.py --self-test)
    # tools/bootstrap_text_fonts.py's pins and the licence texts they must
    # match. It downloads nothing.
    add_test(NAME text-fonts-bootstrap-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootstrap_text_fonts.py --self-test)
    # tools/bootstrap_accesskit.py reads its pin, refuses a bad archive and
    # reuses a tree that matches the pin. It downloads nothing.
    add_test(NAME accesskit-bootstrap-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/bootstrap_accesskit.py --self-test)
    # tools/language_pack_check.py on the tests' pseudo-language pack: the
    # pack reads, and its coverage is told.
    add_test(NAME language-pack-check-pseudo COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/language_pack_check.py
      ${CMAKE_CURRENT_SOURCE_DIR}/src/data/languages/tests/pseudo-pack)
    set_tests_properties(fixed-width-rewrite-selftest format-check-selftest licensing-check-selftest
      sdl-bootstrap-selftest macos-deps-bootstrap-selftest ios-deps-bootstrap-selftest
      text-fonts-bootstrap-selftest accesskit-bootstrap-selftest language-pack-check-pseudo
      PROPERTIES TIMEOUT 60)
  endif()
endif()

if(WIN32)
  set(oa_executables oa-tool)
  if(TARGET oa-update AND OA_SELF_UPDATE)
    list(APPEND oa_executables oa-update)
  endif()
  if(OA_BUILD_PLATFORM)
    list(APPEND oa_executables oa-platform)
  endif()
  if(BUILD_TESTING)
    list(APPEND oa_executables oa-hpi-codec-test oa-assets-test)
  endif()
  foreach(target IN LISTS oa_executables)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:${target}>"
        "-DDEST=$<TARGET_FILE_DIR:${target}>" -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/copy_runtime.cmake)
  endforeach()
endif()

add_subdirectory(src/totala/ui/gadget-render)
add_subdirectory(src/totala/ui/frontend-dialogs)
add_subdirectory(tests/content)
add_subdirectory(tests/kingdoms)
add_subdirectory(tests/registry-spec)
if(TARGET oa-game AND OA_SELF_CHECKS)
  target_sources(oa-game PRIVATE src/totala/app/runtime_dialog_checks.cpp)
endif()

# Network play: the multiplayer screens, the network session and match, and
# oa-game's extension oa-app-netgame, which takes the 3.1c network switches
# -c -e -h -n -p -t the game otherwise refuses. Its state for each runtime
# (src/totala/app/netgame/network_play.hpp) is its extension's own, and Runtime's
# friend. Registered before any other extension, so that the others come
# after it in the extension list. The .tad format is added above, before
# oa-tool, which links it.
add_subdirectory(src/totala/ui/frontend-multiplayer)
add_subdirectory(src/ui/map-previews)
# The map browser: More maps… over the map lists opens it on the OA layer.
add_subdirectory(src/ui/map-browser)
# The mutator picker. This module is its model: order, prerequisites and options.
add_subdirectory(src/ui/mutator-picker)
# The brain seat picker. This module is its model: the choice, the rows and the seat's words.
add_subdirectory(src/ui/brain-picker)
add_subdirectory(src/netgame/transport)
add_subdirectory(src/netgame/socket)
add_subdirectory(src/netgame/match-records)
add_subdirectory(src/netgame/room-loadout)
add_subdirectory(src/netgame/recorder-commands)
add_subdirectory(src/totala/netgame)
# The fixture's library serves --check-map-pack-lists. Its tool and test are
# built only with the tests (http-fixture/CMakeLists.txt).
if(BUILD_TESTING OR OA_SELF_CHECKS)
  add_subdirectory(src/netgame/http-fixture)
endif()
# Fetches catalogues and packages over plain HTTP.
add_subdirectory(src/netgame/http)
add_subdirectory(src/totala/netgame/replication)
add_subdirectory(src/totala/netgame/match)
add_subdirectory(src/totala/netgame/frontend)
add_subdirectory(src/totala/netgame/console)
add_subdirectory(src/totala/netgame/sync)
add_subdirectory(src/totala/netgame/messages)
# Catalogues are fetched with the HTTP client src/totala/netgame adds, so this
# library follows that directory. oa-game is linked earlier in this file,
# before the client exists: the content library cannot be named in
# oa_game_libraries at that list's declaration. The game is linked with it
# here, and the name is appended for the extension SDK below, which reads
# the same list.
add_subdirectory(src/app/content)
if(TARGET oa-game)
  target_link_libraries(oa-game PRIVATE oa-app-content)
endif()
list(APPEND oa_game_libraries oa-app-content)
add_subdirectory(src/app/update)
if(TARGET oa-game)
  target_link_libraries(oa-game PRIVATE oa-app-update)
endif()
list(APPEND oa_game_libraries oa-app-update)
add_subdirectory(src/totala/session/demo)
add_subdirectory(src/totala/app/netgame)
# The command line reads a launch file. The options library does not link
# back, so this is not a cycle. The link stays in this file: the netgame
# directory does not link a target it does not own.
if(TARGET oa-app-game-options AND TARGET oa-app-netgame-options)
  target_link_libraries(oa-app-game-options PRIVATE oa-app-netgame-options)
endif()
if(TARGET oa-app-netgame)
  oa_add_extension(oa-app-netgame INIT oa_extension_init_netgame
                   SHELL_INIT oa_extension_init_netgame_shell SWITCHES cehnpty)
endif()
# The screen-reader tree as its own library, so the check under
# src/app/automation can link it without naming a file outside that
# directory. The game still compiles this source itself: the bridge stays
# on oa-game's own link line. The check defines canvas_to_window, so this
# library is not what the game links.
if(TARGET oa-platform-screen-reader)
  add_library(oa-app-screen-reader-tree EXCLUDE_FROM_ALL src/totala/app/screen_reader_tree.cpp)
  add_library(oa::app::screen_reader_tree ALIAS oa-app-screen-reader-tree)
  target_compile_features(oa-app-screen-reader-tree PRIVATE cxx_std_20)
  target_link_libraries(oa-app-screen-reader-tree PRIVATE oa-app-headers
    oa-platform-screen-reader SDL3::SDL3)
  if(MSVC AND NOT OA_SCREEN_READER_COMPILED_OUT)
    target_compile_options(oa-app-screen-reader-tree PRIVATE /external:W0)
  endif()
endif()
# The automation endpoint: the automation protocol's codec, and the
# endpoint a program on this machine drives the game through, oa-game's
# extension oa-app-automation, which takes --fark, --fark-address and
# --fark-file and does nothing without --fark. Registered after network
# play's, so that it comes after it in the extension list.
add_subdirectory(src/app/automation)
if(TARGET oa-app-automation)
  oa_add_extension(oa-app-automation INIT oa_extension_init_automation
                   SHELL_INIT oa_extension_init_automation_shell)
endif()
# The family's ring reads the control listing. The endpoint links that
# library privately, so the game links it for the headers and the list.
if(TARGET oa-game AND TARGET oa-app-automation-core)
  target_link_libraries(oa-game PRIVATE oa-app-automation-core)
endif()
# The tree's sources include the automation listing's header. That target
# exists only after the directory above.
if(TARGET oa-app-screen-reader-tree AND TARGET oa-app-automation-core)
  target_link_libraries(oa-app-screen-reader-tree PRIVATE oa-app-automation-core)
endif()
# MCP on standard input and output. Registered after the automation
# endpoint, so the endpoint's option check binds --status-stdout before
# --mcp refuses sharing standard output with it, and a switch is offered
# to MCP first.
add_subdirectory(src/app/mcp)
if(TARGET oa-app-mcp)
  oa_add_extension(oa-app-mcp INIT oa_extension_init_mcp
                   SHELL_INIT oa_extension_init_mcp_shell)
endif()
# The tests' view of the installation network play's tests read
# (oa/test/netgame_installs.hpp), and network play's launch bound to a
# record, for tests that check what a caller of network play's API asked
# of it (oa/test/netgame_launch_record.hpp).
add_library(oa-netgame-test-installs INTERFACE)
add_library(oa::netgame::test_installs ALIAS oa-netgame-test-installs)
target_link_libraries(oa-netgame-test-installs INTERFACE oa-test-game-data oa-formats-hpi)
add_library(oa-netgame-test-launch STATIC tests/support/src/netgame_launch_record.cpp)
add_library(oa::netgame::test_launch ALIAS oa-netgame-test-launch)
target_include_directories(oa-netgame-test-launch PUBLIC tests/support/include)
target_link_libraries(oa-netgame-test-launch PUBLIC oa-app-netgame-launch PRIVATE oa-app-netgame-launch-binding)

# Kingdoms libraries, each registered empty so later work stays in its own
# directory. New shared format readers Kingdoms needs are registered the
# same way. The Kingdoms online client is registered with the online client.
add_subdirectory(src/formats/bink)
add_subdirectory(src/formats/crt)
add_subdirectory(src/formats/flash3)
add_subdirectory(src/formats/gltf)
add_subdirectory(src/formats/content-needs)
add_subdirectory(src/formats/graphics-pack)
add_subdirectory(src/formats/jpeg)
add_subdirectory(src/formats/gui)
add_subdirectory(src/formats/palette-sets)
add_subdirectory(src/formats/tsf)
add_subdirectory(src/kingdoms/app)
if(BUILD_TESTING AND IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}" AND TARGET oa-game AND TARGET oa-tool)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    # A raised map side, one unit value from a mod folder, and the picker
    # line each launch prints. The checks run oa-game, not this directory's
    # build tree.
    oa_add_kingdoms_native_check(native-kingdoms-map-side-base ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_map_side.py" base
      $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-map-side-raised ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_map_side.py" raised
      $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-mod-unit ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_mod_unit.py"
      $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-shore-walk ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_shore_walk.py"
      $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-command-orders ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_command_orders.py"
      $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-followed-view ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_followed_view.py"
      $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
    set_tests_properties(native-kingdoms-map-side-base native-kingdoms-map-side-raised
      native-kingdoms-mod-unit PROPERTIES TIMEOUT 600)
    # Two engines on the loopback address agree on unit data and the host's
    # mutators before a match, and refuse when they do not.
    oa_add_kingdoms_native_check(native-kingdoms-room-agree ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_room_agree.py"
      $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-room-agree)
      set_tests_properties(native-kingdoms-room-agree PROPERTIES TIMEOUT 1200 RUN_SERIAL TRUE)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-diplomacy ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_diplomacy.py"
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-diplomacy)
      set_tests_properties(native-kingdoms-diplomacy PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
    endif()
    oa_add_kingdoms_native_check(native-kingdoms-console-chat ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_console_chat.py"
      $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-console-chat)
      set_tests_properties(native-kingdoms-console-chat PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
    endif()
    foreach(when startup running played language)
      oa_add_kingdoms_native_check(native-kingdoms-open-${when} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_open_files.py"
        $<TARGET_FILE:oa-game> ${when})
      set_tests_properties(native-kingdoms-open-${when} PROPERTIES TIMEOUT 240)
    endforeach()
    # The automation endpoint in one live session: a skirmish lost and a
    # mission won, each from the main menu and back to it.
    oa_add_kingdoms_native_check(native-kingdoms-fark-defeat ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_fark.py" defeat
      --native $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-fark-victory ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_fark.py" victory
      --native $<TARGET_FILE:oa-game>)
    oa_add_kingdoms_native_check(native-kingdoms-fark-scaled ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_fark.py" scaled
      --native $<TARGET_FILE:oa-game>)
    foreach(size 640x480 1920x1080)
      oa_add_kingdoms_native_check(native-kingdoms-fark-own-${size} ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_fark.py" own
        --native $<TARGET_FILE:oa-game> --resolution ${size})
    endforeach()
    set_tests_properties(native-kingdoms-fark-defeat native-kingdoms-fark-victory
      native-kingdoms-fark-scaled native-kingdoms-fark-own-640x480
      native-kingdoms-fark-own-1920x1080 PROPERTIES TIMEOUT 600)
    # The endpoint's client goes on from Total Annihilation to Kingdoms.
    if(IS_DIRECTORY "${OA_GAME_DIR}")
      oa_add_kingdoms_native_check(native-kingdoms-fark-switch ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/src/kingdoms/app/tests/check_native_fark.py" switch
        --native $<TARGET_FILE:oa-game> --totala-dir "${OA_GAME_DIR}")
      set_tests_properties(native-kingdoms-fark-switch PROPERTIES TIMEOUT 600)
    endif()
  endif()
endif()
add_subdirectory(src/kingdoms/app/extension)
add_subdirectory(src/kingdoms/audio/music)
add_subdirectory(src/kingdoms/audio/sound)
add_subdirectory(src/kingdoms/core/combat)
add_subdirectory(src/kingdoms/core/game)
add_subdirectory(src/kingdoms/core/net)
add_subdirectory(src/kingdoms/core/ui)
add_subdirectory(src/kingdoms/core/unit)
add_subdirectory(src/kingdoms/data/campaign)
add_subdirectory(src/kingdoms/data/campaign-runtime)
add_subdirectory(src/kingdoms/data/content-digest)
add_subdirectory(src/kingdoms/data/defs/ai)
add_subdirectory(src/kingdoms/data/defs/canbuild)
add_subdirectory(src/kingdoms/data/defs/effects)
add_subdirectory(src/kingdoms/data/defs/features)
add_subdirectory(src/kingdoms/data/defs/misc)
add_subdirectory(src/kingdoms/data/defs/movement)
add_subdirectory(src/kingdoms/data/defs/sides)
add_subdirectory(src/kingdoms/data/defs/sounds)
add_subdirectory(src/kingdoms/data/defs/units)
add_subdirectory(src/kingdoms/data/languages)
add_subdirectory(src/kingdoms/data/mods)
add_subdirectory(src/kingdoms/data/persist)
add_subdirectory(src/kingdoms/data/tdf)
add_subdirectory(src/kingdoms/data/unclassified)
add_subdirectory(src/kingdoms/media/unclassified)
add_subdirectory(src/kingdoms/media/video)
add_subdirectory(src/kingdoms/netgame/control)
add_subdirectory(src/kingdoms/netgame/launch)
add_subdirectory(src/kingdoms/netgame/lobby)
add_subdirectory(src/kingdoms/netgame/match)
add_subdirectory(src/kingdoms/netgame/match-status)
add_subdirectory(src/kingdoms/netgame/records)
add_subdirectory(src/kingdoms/netgame/session)
add_subdirectory(src/kingdoms/netgame/transport)
add_subdirectory(src/kingdoms/netgame/unclassified)
add_subdirectory(src/kingdoms/platform)
add_subdirectory(src/kingdoms/present/blit)
add_subdirectory(src/kingdoms/present/core)
add_subdirectory(src/kingdoms/present/effects)
add_subdirectory(src/kingdoms/present/live)
add_subdirectory(src/kingdoms/present/model)
add_subdirectory(src/kingdoms/present/output)
add_subdirectory(src/kingdoms/present/palette)
add_subdirectory(src/kingdoms/present/scene)
add_subdirectory(src/kingdoms/present/surface)
add_subdirectory(src/kingdoms/present/terrain)
add_subdirectory(src/kingdoms/present/terrain-cache)
add_subdirectory(src/kingdoms/present/unclassified)
add_subdirectory(src/kingdoms/present/view)
add_subdirectory(src/kingdoms/session/demo)
add_subdirectory(src/kingdoms/session/recorder)
add_subdirectory(src/kingdoms/session/recording)
add_subdirectory(src/kingdoms/sim/ai)
add_subdirectory(src/kingdoms/sim/brains)
add_subdirectory(src/kingdoms/sim/combat)
add_subdirectory(src/kingdoms/sim/construction)
add_subdirectory(src/kingdoms/sim/core)
add_subdirectory(src/kingdoms/sim/economy)
add_subdirectory(src/kingdoms/sim/features)
add_subdirectory(src/kingdoms/sim/health)
add_subdirectory(src/kingdoms/sim/map)
add_subdirectory(src/kingdoms/sim/movement)
add_subdirectory(src/kingdoms/sim/orders)
add_subdirectory(src/kingdoms/sim/scenario)
add_subdirectory(src/kingdoms/sim/script)
add_subdirectory(src/kingdoms/sim/spells)
add_subdirectory(src/kingdoms/sim/unclassified)
add_subdirectory(src/kingdoms/sim/visibility)
add_subdirectory(src/kingdoms/ui/campaign)
add_subdirectory(src/kingdoms/ui/console)
add_subdirectory(src/kingdoms/ui/frontend)
add_subdirectory(src/kingdoms/ui/gui)
add_subdirectory(src/kingdoms/ui/hud)
add_subdirectory(src/kingdoms/ui/ingame-menus)
add_subdirectory(src/kingdoms/ui/input)
add_subdirectory(src/kingdoms/ui/language)
add_subdirectory(src/kingdoms/ui/multiplayer)
add_subdirectory(src/kingdoms/ui/screens/campaign)
add_subdirectory(src/kingdoms/ui/screens/dialogs)
add_subdirectory(src/kingdoms/ui/screens/endgame)
add_subdirectory(src/kingdoms/ui/screens/hud)
add_subdirectory(src/kingdoms/ui/screens/ingame-menus)
add_subdirectory(src/kingdoms/ui/screens/loadsave)
add_subdirectory(src/kingdoms/ui/screens/mainmenu)
add_subdirectory(src/kingdoms/ui/screens/movies)
add_subdirectory(src/kingdoms/ui/screens/multiplayer)
add_subdirectory(src/kingdoms/ui/screens/options)
add_subdirectory(src/kingdoms/ui/screens/skirmish)
add_subdirectory(src/kingdoms/ui/shell)
add_subdirectory(src/kingdoms/ui/text)
add_subdirectory(src/kingdoms/ui/touch)
add_subdirectory(src/kingdoms/ui/unclassified)
add_subdirectory(src/kingdoms/unclassified/no-area)
# A third game made of nothing but the seams, for the check that they are
# enough. Only a build with tests registers it.
if(BUILD_TESTING AND OA_BUILD_PLATFORM)
  add_subdirectory(src/app/tests/fixture-game)
endif()
# The table of the games oa-game can start, written from the starts the games
# above registered (cmake/OaGameStarts.cmake). It comes after the module of
# every game's start, and only the program links it.
add_subdirectory(src/app/games)
if(TARGET oa-game)
  target_link_libraries(oa-game PRIVATE oa-app-games)
  # A word --game does not take ends the program, which names the games the
  # table holds.
  if(BUILD_TESTING)
    get_property(oa_game_start_ids GLOBAL PROPERTY OA_GAME_STARTS)
    list(POP_BACK oa_game_start_ids oa_game_start_last)
    list(JOIN oa_game_start_ids ", " oa_game_start_choices)
    if(oa_game_start_choices)
      string(APPEND oa_game_start_choices " or ")
    endif()
    string(APPEND oa_game_start_choices "${oa_game_start_last}")
    add_test(NAME native-game-word-refused COMMAND oa-game --game no-such-game --skip-intro --mute)
    set_tests_properties(native-game-word-refused PROPERTIES TIMEOUT 120
      PASS_REGULAR_EXPRESSION "open-annihilation: --game must be ${oa_game_start_choices}\n")
    # Total Annihilation's camera input through its own runtime: oa-game's
    # objects without its main(), so that the test drives the code players run.
    add_executable(oa-app-ta-camera-adapter-test src/totala/app/ta_camera_adapter_test.cpp
      $<FILTER:$<TARGET_OBJECTS:oa-game>,EXCLUDE,src/totala/app/main\\.cpp>)
    target_include_directories(oa-app-ta-camera-adapter-test PRIVATE src/totala/app)
    target_link_libraries(oa-app-ta-camera-adapter-test PRIVATE oa-app-headers
      oa-app-shell-battle-camera oa-sim-gameplay-input oa-ui-engine-settings
      $<TARGET_PROPERTY:oa-game,LINK_LIBRARIES> oa-test-support oa-test-game-data oa-options)
    oa_add_game_data_test(app-ta-camera-adapter oa-app-ta-camera-adapter-test)
    set_property(TEST app-ta-camera-adapter APPEND PROPERTY
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    set_tests_properties(app-ta-camera-adapter PROPERTIES TIMEOUT 300)
  endif()
endif()

# A project that adds this engine with add_subdirectory registers its
# extension libraries with oa_add_extension afterwards
# (cmake/OaExtensions.cmake); a library that includes runtime.hpp links
# oa::extension-sdk. Before adding the engine, one of those projects may set
# OA_RUNTIME_EXTENSION_MEMBERS, the absolute path of a header of members
# runtime.hpp includes inside class Runtime. It is frozen: it may only shrink
# (tools/check_runtime_surface.py) until hooks and declared headers replace
# it. oa-game's own sources and, through the SDK, the extensions' see the
# same Runtime; a unit that sees another fails to link
# (src/totala/app/extension_members.cpp). tests/extension checks that it does, and
# holds the recorder test extensions, which name their own members header
# here when OA_RECORD_EXTENSION_HOOKS is on.
add_subdirectory(tests/extension)
if(TARGET oa-game)
  set(oa_runtime_members_definition "")
  if(OA_RUNTIME_EXTENSION_MEMBERS)
    if(NOT IS_ABSOLUTE "${OA_RUNTIME_EXTENSION_MEMBERS}" OR NOT EXISTS "${OA_RUNTIME_EXTENSION_MEMBERS}")
      message(FATAL_ERROR "OA_RUNTIME_EXTENSION_MEMBERS (\"${OA_RUNTIME_EXTENSION_MEMBERS}\") "
        "must be the absolute path of an existing header")
    endif()
    set(oa_runtime_members_definition "OA_RUNTIME_EXTENSION_MEMBERS=\"${OA_RUNTIME_EXTENSION_MEMBERS}\"")
  endif()
  # What an extension library compiles and links against: extension.hpp,
  # and runtime.hpp with the libraries oa-game's own sources use (those
  # above and the frontend dialogs).
  add_library(oa-extension-sdk INTERFACE)
  add_library(oa::extension::sdk ALIAS oa-extension-sdk)
  # The name the projects that build on the engine link.
  add_library(oa::extension-sdk ALIAS oa-extension-sdk)
  target_link_libraries(oa-extension-sdk INTERFACE oa-app-headers)
  target_link_libraries(oa-extension-sdk INTERFACE oa-ui-display-layout)
  target_link_libraries(oa-extension-sdk INTERFACE SDL3::SDL3 ${oa_game_libraries} oa-ui-frontend-dialogs)
  target_compile_definitions(oa-extension-sdk INTERFACE ${oa_runtime_members_definition})
  target_compile_definitions(oa-game PRIVATE ${oa_runtime_members_definition})
  target_sources(oa-game PRIVATE src/totala/app/extension_members.cpp)
  option(OA_BONEYARDS "Build the Boneyards into the game" ON)
  # Desktop packages only. Windows 95 cannot link the module. iOS and Android
  # leave it out so the phone and tablet main menu stays the desktop game's.
  # Forcing the cache corrects a tree configured while the default was on.
  if(OA_WINDOWS_95 OR CMAKE_SYSTEM_NAME STREQUAL "iOS" OR CMAKE_SYSTEM_NAME STREQUAL "Android")
    set(OA_BONEYARDS OFF CACHE BOOL "Build the Boneyards into the game" FORCE)
  endif()
  if(OA_BONEYARDS)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/OaBoneyards.cmake")
    if(TEST native-games-switch)
      set_property(TEST native-games-switch APPEND PROPERTY ENVIRONMENT
        "OA_CHECK_OVERLAY_EXTENSION=oa-boneyards-extension")
    endif()
  endif()
  # The registered extensions are listed and linked when the configure ends.
  oa_schedule_extension_list()
endif()
# The interface toolkit's window, control and record bodies serve both games'
# interfaces, so they are built whether or not the Boneyards are, on every
# platform. Its tests use the Boneyards module's helpers and installs, so
# they are built only with that module, as before. Without the module only
# what the games' interfaces link is built; the chat faces are not.
set(oa_toolkit_build_testing "${BUILD_TESTING}")
set(oa_toolkit_exclude "")
if(NOT OA_BONEYARDS)
  set(BUILD_TESTING OFF)
  set(oa_toolkit_exclude EXCLUDE_FROM_ALL)
endif()
add_subdirectory(src/boneyards/toolkit ${oa_toolkit_exclude})
set(BUILD_TESTING "${oa_toolkit_build_testing}")
# tools/check_runtime_surface.py, which holds an extension's members header,
# when it has one, and its use of Runtime's private names to
# tools/runtime-surface-baseline.json,
# still measures what it should in a small built-in tree; and every name that
# baseline allows is still a private name of Runtime, so renaming, removing
# or publishing one changes the baseline, and the extension, with it.
if(BUILD_TESTING)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME runtime-surface-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_runtime_surface.py --self-test)
    add_test(NAME runtime-surface-names COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_runtime_surface.py --baseline-names)
    set_tests_properties(runtime-surface-selftest runtime-surface-names PROPERTIES TIMEOUT 60)
    # Engine code calls every hook of the extension tables through call_hook
    # (hook_call.hpp), and each hook's handling there agrees with its
    # documentation.
    add_test(NAME hook-calls-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_hook_calls.py --self-test)
    add_test(NAME hook-calls COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_hook_calls.py)
    set_tests_properties(hook-calls-selftest PROPERTIES TIMEOUT 60)
    # The scan reads every source once, about 20 s of one core on a laptop;
    # beside a parallel ctest of the whole build it overran 60 s on every
    # attempt once 0.8 had grown the sources.
    set_tests_properties(hook-calls PROPERTIES TIMEOUT 240)
    # Every test of this build is named as the naming rule says
    # (docs/development/conventions.md); the check asks ctest for the
    # tests, so it sees every directory's.
    add_test(NAME ctest-names-selftest COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_ctest_names.py --self-test)
    add_test(NAME ctest-names COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_ctest_names.py --ctest ${CMAKE_CTEST_COMMAND}
      --build ${CMAKE_CURRENT_BINARY_DIR} --config "$<CONFIG>" --skip-code ${OA_GAME_DATA_SKIP_CODE})
    set_tests_properties(ctest-names-selftest PROPERTIES TIMEOUT 120)
    set_tests_properties(ctest-names PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
  endif()
endif()
# The project's licence, the attributions and the licence texts they link to
# travel beside every executable the packages ship; with the game they go in
# its OA_GAME_FILES_DIR, the bundle's Resources on macOS, and follow
# whatever the extensions add there (their GAME_FILES, which the script
# cmake/OaExtensions.cmake writes runs). The executables may share a
# directory, so the copies take turns on one lock. An executable copies them
# when it links, and a change to the notices alone links it again (in Ninja
# and Makefile builds), so a build tree never keeps older notices than its
# sources.
# The fonts travel with the game in the fonts folder of its
# OA_GAME_FILES_DIR, where oa::platform::text_font::bundled_font_directory()
# finds them (cmake/OaTextFonts.cmake).
if(TARGET oa-game)
  oa_copy_text_fonts(oa-game "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>")
  # The built-in registry descriptors, beside the fonts
  # (cmake/OaRegistries.cmake).
  oa_copy_registries(oa-game "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>")
  # Classic's package, beside the registries. A cross build packs it with
  # OA_HOST_OA_TOOL and skips it when that option is empty
  # (cmake/OaBrains.cmake).
  oa_pack_classic_brain(oa-game "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>")
  # The engine ships no language packs. It does ship the interface
  # catalogue, languages/interface.tdf, the engine's own words in German,
  # French, Spanish and Italian. The game reads that file with every other
  # catalogue file in the languages folder beside the fonts, the same reader
  # a pack's interface.tdf uses. Builds before 0.8 copied zh-Hans into that
  # folder, and the game reads a pack there as the packager's, so the folder
  # is cleared after each link and only the catalogue is put back.
  set(oa_interface_catalogue "${CMAKE_CURRENT_SOURCE_DIR}/languages/interface.tdf")
  set_property(TARGET oa-game APPEND PROPERTY LINK_DEPENDS "${oa_interface_catalogue}")
  add_custom_command(TARGET oa-game POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf
      "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>/languages"
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>/languages"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${oa_interface_catalogue}"
      "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>/languages/interface.tdf"
    VERBATIM)
endif()
file(GLOB oa_notice_licenses CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/licenses/*")
set(oa_notice_files "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/ATTRIBUTIONS.md"
  ${oa_notice_licenses} "${CMAKE_CURRENT_SOURCE_DIR}/tools/copy_notices.cmake")
set(oa_shipped_programs oa-game oa-intro oa-tool)
if(OA_SELF_UPDATE)
  list(APPEND oa_shipped_programs oa-update)
endif()
foreach(target IN LISTS oa_shipped_programs)
  if(NOT TARGET ${target})
    continue()
  endif()
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${oa_notice_files})
  set(oa_extension_files "")
  set(oa_notices_dir "$<TARGET_FILE_DIR:${target}>")
  if(target STREQUAL "oa-game")
    set(oa_extension_files COMMAND ${CMAKE_COMMAND}
      -P "${CMAKE_CURRENT_BINARY_DIR}/generated/extension-game-files-$<CONFIG>.cmake")
    set(oa_notices_dir "$<GENEX_EVAL:$<TARGET_PROPERTY:oa-game,OA_GAME_FILES_DIR>>")
  endif()
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${oa_notices_dir}"
    ${oa_extension_files}
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
      "-DDEST=${oa_notices_dir}"
      "-DLOCK_FILE=${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/oa-notices.lock"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/copy_notices.cmake"
    VERBATIM)
endforeach()
# Ad hoc, after every file the build copies into the bundle. The helper is
# signed first, then the application, so codesign --verify --strict accepts it.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND TARGET oa-game AND TARGET oa-update)
  add_custom_command(TARGET oa-game POST_BUILD
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_CONTENT_DIR:oa-game>/MacOS/oa-update"
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:oa-game>"
    VERBATIM)
endif()
# oa-doc-check compiles the public headers with Clang's documentation
# warnings as errors, and the test doc-check builds it
# (cmake/OaDocumentationCheck.cmake).
include("${CMAKE_CURRENT_LIST_DIR}/cmake/OaDocumentationCheck.cmake")
oa_add_documentation_check()

# Every module keeps to the layout: no include directory or source reaches
# into another module, every include has a link path, links follow the
# layer order and names follow the naming rule (tools/check_layout.py,
# within tools/layout-baseline.json). The check reads the targets as this
# configuration defines them.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/OaLayout.cmake")
oa_register_layout_check()
