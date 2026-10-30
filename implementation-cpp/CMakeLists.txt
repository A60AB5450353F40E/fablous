cmake_minimum_required(VERSION 3.16)
project(Fablous CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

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
add_executable(abla_equiv
    src/block_ticks.cpp
    src/abla_ticks.cpp
    src/abla_equiv.cpp)
add_executable(abla_ticks_test
    src/abla_ticks.cpp
    src/abla_legacy.cpp
    src/abla_ticks_test.cpp)
add_executable(asert_cli
    src/asert_cli.cpp
    src/asert_ticks.cpp)
add_executable(asert_ticks_test
    src/asert_ticks.cpp
    src/asert_ticks_test.cpp)
add_executable(bip34_test
    src/bip34_test.cpp)
add_executable(timelock_ticks_test
    src/block_ticks.cpp
    src/timelock_ticks_test.cpp)
add_executable(timelock_cli
    src/block_ticks.cpp
    src/timelock_cli.cpp)
add_executable(parking_finalization_ticks_test
    src/block_ticks.cpp
    src/parking_finalization_ticks_test.cpp)
add_executable(subsidy_ticks_test
    src/block_ticks.cpp
    src/subsidy_ticks_test.cpp)
add_executable(blockchain_test
    src/blockchain_test.cpp
    src/block_ticks.cpp
    src/abla_ticks.cpp
    src/asert_ticks.cpp)

# Compile options
target_compile_options(ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)
target_compile_options(abla_cli
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)
target_compile_options(abla_equiv PRIVATE -Wall -Wextra -pedantic)
target_compile_options(abla_ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow -Wconversion)
target_compile_options(asert_cli
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(asert_ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(bip34_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(timelock_ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(timelock_cli
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(parking_finalization_ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(subsidy_ticks_test
    PRIVATE -Wall -Wextra -pedantic -Wshadow)
target_compile_options(blockchain_test PRIVATE -Wall -Wextra -pedantic)

# Link libraries
target_link_libraries(abla_cli
    CLI11::CLI11)
target_link_libraries(asert_cli
    CLI11::CLI11)
target_link_libraries(abla_equiv
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(abla_ticks_test
    CLI11::CLI11
    nlohmann_json::nlohmann_json)
target_link_libraries(asert_ticks_test
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(bip34_test
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(ticks_test
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(timelock_ticks_test
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(timelock_cli
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(parking_finalization_ticks_test
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(subsidy_ticks_test
    nlohmann_json::nlohmann_json
    CLI11::CLI11)
target_link_libraries(blockchain_test CLI11::CLI11)
