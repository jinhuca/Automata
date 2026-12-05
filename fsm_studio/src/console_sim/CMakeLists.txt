cmake_minimum_required(VERSION 3.21)

# Standalone generator-console simulator. Depends only on the header-only fsm
# library (src/fsm/fsm.hpp) — no Qt, no RxCpp — so it builds with any C++20
# compiler. Build directly:
#   cmake -S src/console_sim -B build-console-sim -G Ninja \
#         -DCMAKE_CXX_COMPILER=<g++> -DCMAKE_MAKE_PROGRAM=<ninja>
#   cmake --build build-console-sim
# or compile in one line:
#   g++ -std=c++20 -I src/fsm src/console_sim/console_sim.cpp -o console_sim
project(console_sim LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(console_sim console_sim.cpp console_model.hpp)
target_include_directories(console_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../fsm)
