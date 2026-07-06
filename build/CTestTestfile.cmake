# CMake generated Testfile for 
# Source directory: E:/novel/gameText/s101cmake-sfml-tetris-main/base2
# Build directory: E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[SmokeTest]=] "E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build/bin/main.exe")
set_tests_properties([=[SmokeTest]=] PROPERTIES  WORKING_DIRECTORY "E:/novel/gameText/s101cmake-sfml-tetris-main/base2/build/bin" _BACKTRACE_TRIPLES "E:/novel/gameText/s101cmake-sfml-tetris-main/base2/CMakeLists.txt;70;add_test;E:/novel/gameText/s101cmake-sfml-tetris-main/base2/CMakeLists.txt;0;")
subdirs("_deps/sfml-build")
