cmake_minimum_required(VERSION 3.20)
project(anetprism C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# OpenDoors is vendored as a plain copy of github.com/RealDeuce/OpenDoors
# (with patches/ applied: the telnet held-CR fix).
set(OPENDOORS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/OpenDoors)

# A console door on every platform.  On Windows it must link
# OpenDoors::StaticConsole: with plain OpenDoors::Static it links fine but
# OpenDoors refuses to start under a console host.
if(WIN32)
    set(OPENDOORS_LINK_TARGET OpenDoors::StaticConsole)
else()
    set(OPENDOORS_LINK_TARGET OpenDoors::Static)
endif()

add_executable(anetprism
    src/main.c src/term.c src/gfx.c src/fx.c src/music_data.c src/board.c src/play.c
    src/ui.c src/data.c src/portraits.c src/battle.c src/story.c src/daily.c src/title.c
    src/lobby.c src/chat.c src/ibbs.c src/player.c src/names.c)
target_compile_options(anetprism PRIVATE -Wall -Wextra)
if(APR_TESTING)
    # test-only keys (auto-play a move, finish an enemy); never in a release
    target_compile_definitions(anetprism PRIVATE APR_TESTING)
endif()
if(WIN32)
    # The resource object only defines resources, so a static library would
    # drop it; add it directly so the local window's toolbar icons appear.
    target_sources(anetprism PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/OpenDoors/src/ODRes.rc)
    target_link_libraries(anetprism PRIVATE winhttp)
else()
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    target_link_libraries(anetprism PRIVATE m Threads::Threads)
endif()
target_link_libraries(anetprism PRIVATE ${OPENDOORS_LINK_TARGET})
