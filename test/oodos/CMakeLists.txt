# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc C6(a)'s harness for OODOS 2.x on the emulated OO-2 (harness.cpp), against ooe-6502's test API at the pinned
# commit; test/oodos/run.sh builds it:
#   cmake -S test/oodos -B build -Dooe-6502_DIR=<ooe-6502 build tree>
cmake_minimum_required(VERSION 3.20)
project(oodosrun CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(ooe-6502 REQUIRED COMPONENTS test_api)
add_executable(oodosrun harness.cpp)
target_link_libraries(oodosrun PRIVATE ooe::test_api)
target_compile_options(oodosrun PRIVATE -Wall -Wextra -Werror)

# oocc#254: the threads tests (threads.cpp), test/oodos/threads.sh's
add_executable(oodosthreads threads.cpp)
target_link_libraries(oodosthreads PRIVATE ooe::test_api)
target_compile_options(oodosthreads PRIVATE -Wall -Wextra -Werror)
