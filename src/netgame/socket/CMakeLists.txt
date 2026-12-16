# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game's TCP/IP sessions and byte streams share one system socket driver.
add_library(oa-netgame-socket socket_host.cpp overlay_route.cpp)
add_library(oa::netgame::socket ALIAS oa-netgame-socket)
target_include_directories(oa-netgame-socket PUBLIC include)
target_compile_features(oa-netgame-socket PUBLIC cxx_std_20)
target_link_libraries(oa-netgame-socket PUBLIC oa-netgame-transport oa-options)

if(WIN32)
  if(OA_WINDOWS_95)
    # Windows 95 ships Winsock 1.1. Winsock 2 arrived with an update to it and
    # with Windows 98, so ws2_32.dll is not on a Windows 95 CD at all.
    target_link_libraries(oa-netgame-socket PUBLIC wsock32)
  else()
    target_link_libraries(oa-netgame-socket PUBLIC ws2_32)
  endif()
endif()
