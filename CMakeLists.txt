cmake_minimum_required(VERSION 3.20)

project(OSVNKey VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(viet_core STATIC
    core/src/config_file.cpp
    core/src/engine.cpp
    core/src/syllable.cpp
    core/src/processor.cpp
    core/src/history.cpp
)
target_include_directories(viet_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/core/include
)
target_compile_features(viet_core PUBLIC cxx_std_20)

add_executable(viet_cli apps/cli.cpp)
target_link_libraries(viet_cli PRIVATE viet_core)

enable_testing()

add_executable(viet_core_test tests/engine_test.cpp)
target_link_libraries(viet_core_test PRIVATE viet_core)
add_test(NAME viet_core_test COMMAND viet_core_test)

add_executable(viet_syllable_test tests/syllable_test.cpp)
target_link_libraries(viet_syllable_test PRIVATE viet_core)
add_test(NAME viet_syllable_test COMMAND viet_syllable_test)

add_executable(viet_telex_test tests/telex_test.cpp)
target_link_libraries(viet_telex_test PRIVATE viet_core)
add_test(NAME viet_telex_test COMMAND viet_telex_test)

add_executable(viet_post_space_test tests/post_space_test.cpp)
target_link_libraries(viet_post_space_test PRIVATE viet_core)
add_test(NAME viet_post_space_test COMMAND viet_post_space_test)

add_executable(viet_config_test tests/config_test.cpp)
target_link_libraries(viet_config_test PRIVATE viet_core)
add_test(NAME viet_config_test COMMAND viet_config_test)

if (APPLE)
    add_subdirectory(platform/macos)

    add_executable(viet_macos_router_test tests/macos_router_test.cpp)
    target_link_libraries(viet_macos_router_test PRIVATE viet_macos_router)
    add_test(NAME viet_macos_router_test COMMAND viet_macos_router_test)

    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(viet_macos_router_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    foreach(target
            viet_core
            viet_cli
            viet_core_test
            viet_syllable_test
            viet_telex_test
            viet_post_space_test
            viet_config_test)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
endif()
