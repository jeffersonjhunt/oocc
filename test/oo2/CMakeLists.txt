# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C2's runners for the emulated OO-2, against ooe-6502's test API at the pinned commit (plans/c2-oo2.md):
#   oo2run     oocc's own: an image run by the ROM monitor, its COM1 output to stdout (oo2run.cpp)
#   s1run816   oodos's stage S1 harness, test/s1/run816.cpp at the pinned oodos, unchanged (answer 3)
# test/oo2/s1.sh and test/oo2/lib.sh build them:
#   cmake -S test/oo2 -B build -Dooe-6502_DIR=<ooe-6502 build tree> -DS1_SRC=<oodos>/test/s1
cmake_minimum_required(VERSION 3.20)
project(oo2runners CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(ooe-6502 REQUIRED COMPONENTS test_api)
add_executable(oo2run oo2run.cpp)
target_link_libraries(oo2run PRIVATE ooe::test_api)
target_compile_options(oo2run PRIVATE -Wall -Wextra -Werror)
if(S1_SRC)
    add_executable(s1run816 ${S1_SRC}/run816.cpp)
    target_link_libraries(s1run816 PRIVATE ooe::test_api)
endif()
