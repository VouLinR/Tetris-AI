# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.30.4)

# Reject any attempt to use a toolchain file. We must not use one because
# we could be downloading it here. If the CMAKE_TOOLCHAIN_FILE environment
# variable is set, the cache variable will have been initialized from it.
unset(CMAKE_TOOLCHAIN_FILE CACHE)
unset(ENV{CMAKE_TOOLCHAIN_FILE})

# We name the project and the target for the ExternalProject_Add() call
# to something that will highlight to the user what we are working on if
# something goes wrong and an error message is produced.

project(freetype-populate NONE)


# Pass through things we've already detected in the main project to avoid
# paying the cost of redetecting them again in ExternalProject_Add()
set(GIT_EXECUTABLE [==[D:/Program Files (x86)/Git/cmd/git.exe]==])
set(GIT_VERSION_STRING [==[2.47.1.windows.1]==])
set_property(GLOBAL PROPERTY _CMAKE_FindGit_GIT_EXECUTABLE_VERSION
  [==[D:/Program Files (x86)/Git/cmd/git.exe;2.47.1.windows.1]==]
)


include(ExternalProject)
ExternalProject_Add(freetype-populate
                     "UPDATE_DISCONNECTED" "False" "GIT_REPOSITORY" "https://github.com/freetype/freetype.git" "EXTERNALPROJECT_INTERNAL_ARGUMENT_SEPARATOR" "GIT_TAG" "VER-2-13-2" "GIT_SHALLOW" "ON" "PATCH_COMMAND" "D:/mingw64/bin/cmake.exe" "-DFREETYPE_DIR=E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build/_deps/freetype-src" "-P" "E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build/_deps/sfml-src/tools/freetype/PatchFreetype.cmake"
                    SOURCE_DIR          "E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build/_deps/freetype-src"
                    BINARY_DIR          "E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build/_deps/freetype-build"
                    CONFIGURE_COMMAND   ""
                    BUILD_COMMAND       ""
                    INSTALL_COMMAND     ""
                    TEST_COMMAND        ""
                    USES_TERMINAL_DOWNLOAD  YES
                    USES_TERMINAL_UPDATE    YES
                    USES_TERMINAL_PATCH     YES
)


