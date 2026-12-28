cmake_minimum_required(VERSION 3.28)

project(
    LinuxGamePatchers
    VERSION 1.0.0
    LANGUAGES CXX)

option(PATCHERS_STATIC "Link the patchers statically, so that they run on any distribution" OFF)
option(PATCHERS_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Use -DFETCHCONTENT_SOURCE_DIR_MEMORYFATIGUE=path to build with a local copy
include(FetchContent)
FetchContent_Declare(
    MemoryFatigue
    GIT_REPOSITORY https://github.com/jwhutchison/MemoryFatigue.git
    GIT_TAG 3e9d94e # v2.1.0
    EXCLUDE_FROM_ALL SYSTEM)
FetchContent_MakeAvailable(MemoryFatigue)

add_library(common STATIC common/patcher.cpp $<TARGET_OBJECTS:fatigue_objects>)
target_include_directories(common PUBLIC common)
target_include_directories(
    common SYSTEM PUBLIC
    ${memoryfatigue_SOURCE_DIR}/fatigue
    ${memoryfatigue_SOURCE_DIR}/include)
target_compile_definitions(common PUBLIC PATCHERS_VERSION="${PROJECT_VERSION}")

# One executable for each game
function(add_patcher target name)
    add_executable(${target} ${ARGN})
    set_target_properties(${target} PROPERTIES OUTPUT_NAME ${name})
    target_compile_options(${target} PRIVATE -Wall -Wextra)
    target_link_libraries(${target} PRIVATE common)
    if(PATCHERS_STATIC)
        target_link_options(${target} PRIVATE -static -s)
    endif()
endfunction()

add_patcher(sekiro sekiropatcher sekiro/main.cpp)

if(PATCHERS_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
