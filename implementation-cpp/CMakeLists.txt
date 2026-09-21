cmake_minimum_required(VERSION 3.16)
project(Fablous CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# Fetch spdlog for logging
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog
    GIT_TAG v1.17.0
)
FetchContent_MakeAvailable(spdlog)

# Fetch CLI11 for argument parsing
FetchContent_Declare(
    CLI11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11
    GIT_TAG v2.6.2
)
FetchContent_MakeAvailable(CLI11)

# Fetch nlohmann for json
FetchContent_Declare(json
  GIT_REPOSITORY https://github.com/nlohmann/json
  GIT_TAG v3.11.3)
FetchContent_MakeAvailable(json)

# Executables
add_executable(ticks_test
    src/block_ticks.cpp
    src/block_ticks_test.cpp)
add_executable(abla_cli
    src/block_ticks.cpp
    src/abla_ticks.cpp
    src/abla_cli.cpp)
add_executable(abla_tests
  src/abla_tests.cpp
  src/abla_legacy.cpp
  src/block_ticks.cpp
  src/abla_ticks.cpp
)
add_executable(abla_equiv
    src/block_ticks.cpp
    src/abla_ticks.cpp
    src/abla_equiv.cpp)

# Compile options
target_compile_options(ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)
target_compile_options(abla_cli
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)
target_compile_options(abla_tests PRIVATE -Wall -Wextra -pedantic)
target_compile_options(abla_equiv PRIVATE -Wall -Wextra -pedantic)

# Link libraries
target_link_libraries(abla_cli
#    spdlog::spdlog
    CLI11::CLI11
)
target_link_libraries(abla_tests
nlohmann_json::nlohmann_json
)
target_link_libraries(abla_equiv nlohmann_json::nlohmann_json
CLI11::CLI11)
