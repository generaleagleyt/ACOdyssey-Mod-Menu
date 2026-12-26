cmake_minimum_required(VERSION 3.20)
project(ModMenu LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static C runtime: the .asi has no extra DLL dependencies.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The ACO Mod Kit (shared code and libraries): the master copy next to this project on the developer's PC, else the
# copy in kit/ (GitHub; scripts/sync-kit.ps1 refreshes it).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../ACO Mod Kit/kit.cmake")
    set(ACO_KIT "${CMAKE_CURRENT_SOURCE_DIR}/../ACO Mod Kit")
else()
    set(ACO_KIT "${CMAKE_CURRENT_SOURCE_DIR}/kit")
endif()
include("${ACO_KIT}/kit.cmake")

add_library(ModMenu SHARED
    src/main.cpp
    src/keys.cpp
    src/ownconfig.cpp
    src/menufile.cpp
    src/menuevents.cpp
    src/padblock.cpp
    src/ui.cpp
    src/zoom.cpp)
aco_kit_use(ModMenu log sigscan startup overlay input gameevents camdata camhold)
target_include_directories(ModMenu PRIVATE include)
target_compile_definitions(ModMenu PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_compile_options(ModMenu PRIVATE /W4 /utf-8)
set_target_properties(ModMenu PROPERTIES SUFFIX ".asi")

# Checks the menu-file reader and the ini writer without the game (test\menufile_test.cpp).
add_executable(MenuFileTest test/menufile_test.cpp src/menufile.cpp src/keys.cpp ${ACO_KIT_SRC}/log.cpp)
target_include_directories(MenuFileTest PRIVATE include src ${ACO_KIT_SRC})
target_compile_definitions(MenuFileTest PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_compile_options(MenuFileTest PRIVATE /W4 /utf-8)
