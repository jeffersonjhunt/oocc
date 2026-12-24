# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C2's runner for the emulated OO-2, against ooe-6502's test API at the pinned commit (plans/c2-oo2.md):
#   oo2run     oocc's own: an image run by the ROM monitor, its COM1 output to stdout (oo2run.cpp)
#              (its --zero and --dump for test/oo2/s1.sh's trial, which oodos's harness ran until oocc#159)
# test/oo2/s1.sh and test/oo2/lib.sh build it:
#   cmake -S test/oo2 -B build -Dooe-6502_DIR=<ooe-6502 build tree>
cmake_minimum_required(VERSION 3.20)
project(oo2runners CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(ooe-6502 REQUIRED COMPONENTS test_api)
add_executable(oo2run oo2run.cpp)
target_link_libraries(oo2run PRIVATE ooe::test_api)
target_compile_options(oo2run PRIVATE -Wall -Wextra -Werror)
