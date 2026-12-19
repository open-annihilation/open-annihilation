# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The running game, with one face in a scratch Graphics folder. Full 3D
# packs the lit picture; Legacy 3D binds none; Software and Hardware 2D
# stay on the classic picture. The game is built with this program.
if(BUILD_TESTING AND OA_SELF_CHECKS AND IS_DIRECTORY "${OA_GAME_DIR}")
  add_executable(oa-app-installed-face-test installed_face_test.cpp)
  target_link_libraries(oa-app-installed-face-test PRIVATE oa-test-support oa-options)
  add_test(NAME app-installed-face
    COMMAND oa-app-installed-face-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>)
  set_tests_properties(app-installed-face PROPERTIES TIMEOUT 300
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
  # The running game with graphics packs past the old limits: a long
  # manifest beside an unreadable pack, a glTF commander and one too large
  # for the card, which the card refuses naming its limit. The log names the
  # pack passed over and the pack the glTF model came from.
  add_executable(oa-app-pack-limits-test pack_limits_test.cpp)
  target_link_libraries(oa-app-pack-limits-test PRIVATE oa-test-support oa-options)
  add_test(NAME app-pack-limits
    COMMAND oa-app-pack-limits-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>)
  set_tests_properties(app-pack-limits PROPERTIES TIMEOUT 300
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
endif()
