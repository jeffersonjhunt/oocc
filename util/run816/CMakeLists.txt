# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# run816: oocc's 65816 test runner on ooe-6502's test API (plans/c0-fork-setup.md, U4).
# Built by ci/run816.sh, which builds ooe-6502 at the commit in ooe-6502.pin and passes its build tree:
#   cmake -S util/run816 -B build -Dooe-6502_DIR=<ooe-6502 build tree>
cmake_minimum_required(VERSION 3.20)
project(run816 CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ooe-6502 REQUIRED COMPONENTS test_api)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/ooe-6502.pin" OOE6502_PIN LIMIT_COUNT 1)

add_executable(run816 run816.cpp)
target_link_libraries(run816 PRIVATE ooe::test_api)
target_compile_definitions(run816 PRIVATE OOE6502_PIN="${OOE6502_PIN}")
target_compile_options(run816 PRIVATE -Wall -Wextra -Werror)
