cmake_minimum_required(VERSION 3.16)
project(Fablous CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# Fetch spdlog for logging
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog
    GIT_TAG v1.14.1
)
FetchContent_MakeAvailable(spdlog)

# Fetch CLI11 for argument parsing
FetchContent_Declare(
    CLI11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11
    GIT_TAG v2.6.1
)
FetchContent_MakeAvailable(CLI11)

# Executables
add_executable(ticks_test
    src/block_ticks.cpp
    src/block_ticks_test.cpp)
add_executable(abla_cli
    src/block_ticks.cpp
    src/abla_ticks.cpp
    src/abla_cli.cpp)

# Compile options
target_compile_options(ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)
target_compile_options(abla_cli
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)

# Link libraries
target_link_libraries(abla_cli
#    spdlog::spdlog
    CLI11::CLI11
)
