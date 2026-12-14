cmake_minimum_required(VERSION 3.16)

project(Fixedpoint LANGUAGES CXX)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------

# The library must work with C++11, 14, 17, 20 and 23 - change it on purpose to test other standards
# (cmake -DFIXEDPOINT_CXX_STANDARD=17 ...).
set(FIXEDPOINT_CXX_STANDARD 23 CACHE STRING "C++ standard used for the library and the tests")
set_property(CACHE FIXEDPOINT_CXX_STANDARD PROPERTY STRINGS 11 14 17 20 23)

option(FIXEDPOINT_SANITIZE "Build with -fsanitize=undefined,address" OFF)
option(FIXEDPOINT_WERROR   "Treat compilation warnings as errors"      OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type (Debug or Release)" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release)
endif()

set(CMAKE_CXX_STANDARD ${FIXEDPOINT_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)                 # -std=c++NN, not -std=gnu++NN
set(CMAKE_POSITION_INDEPENDENT_CODE ON)       # -fPIC
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Same flags as the old builder.py
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O1")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(CMAKE_CXX_FLAGS_RELEASE "-O3 -Ofast -DNDEBUG")
    else()
        # new clang reports -Ofast as deprecated, this is its equivalent
        set(CMAKE_CXX_FLAGS_RELEASE "-O3 -ffast-math -DNDEBUG")
    endif()
endif()

set(FIXEDPOINT_SOURCE_DIR "${PROJECT_SOURCE_DIR}/src")
set(FIXEDPOINT_PLOTS_DIR  "${PROJECT_SOURCE_DIR}/plots")

# test_2 writes plot data to "plots/" relative to the working directory, std::ofstream does not create it.
file(MAKE_DIRECTORY "${FIXEDPOINT_PLOTS_DIR}")

# ---------------------------------------------------------------------------
# Common compile settings
# ---------------------------------------------------------------------------

add_library(fixedpoint_options INTERFACE)
target_include_directories(fixedpoint_options INTERFACE "${FIXEDPOINT_SOURCE_DIR}")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(fixedpoint_options INTERFACE -Wall -Wextra)
    if(FIXEDPOINT_WERROR)
        target_compile_options(fixedpoint_options INTERFACE -Werror)
    endif()
    if(FIXEDPOINT_SANITIZE)
        target_compile_options(fixedpoint_options INTERFACE -fsanitize=undefined,address -fno-omit-frame-pointer)
        target_link_options(fixedpoint_options INTERFACE -fsanitize=undefined,address)
    endif()
endif()

# ---------------------------------------------------------------------------
# Sources: like builder.py - every .cpp in src/ with main() is a program, the rest is the library.
# ---------------------------------------------------------------------------

file(GLOB_RECURSE FIXEDPOINT_ALL_SOURCES CONFIGURE_DEPENDS
    "${FIXEDPOINT_SOURCE_DIR}/*.cpp" "${FIXEDPOINT_SOURCE_DIR}/*.c")
list(SORT FIXEDPOINT_ALL_SOURCES)

set(FIXEDPOINT_LIB_SOURCES "")
set(FIXEDPOINT_PROGRAMS "")
foreach(source IN LISTS FIXEDPOINT_ALL_SOURCES)
    file(STRINGS "${source}" main_lines REGEX "(int|void)[ \t]+main[ \t]*\\(")
    if(main_lines)
        list(APPEND FIXEDPOINT_PROGRAMS "${source}")
    else()
        list(APPEND FIXEDPOINT_LIB_SOURCES "${source}")
    endif()
endforeach()

add_library(fixedpoint STATIC ${FIXEDPOINT_LIB_SOURCES})
target_link_libraries(fixedpoint PUBLIC fixedpoint_options)
if(UNIX)
    target_link_libraries(fixedpoint PUBLIC m)
endif()

# ---------------------------------------------------------------------------
# Programs and tests
# ---------------------------------------------------------------------------

enable_testing()

foreach(source IN LISTS FIXEDPOINT_PROGRAMS)
    get_filename_component(name "${source}" NAME_WE)
    add_executable(${name} "${source}")
    target_link_libraries(${name} PRIVATE fixedpoint)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

    if(name MATCHES "[tT][eE][sS][tT]")
        # Run from the repository root, so the plot data lands in <repo>/plots/ as before.
        add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        if(FIXEDPOINT_SANITIZE)
            set_tests_properties(${name} PROPERTIES
                ENVIRONMENT "UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1")
        endif()
    endif()
endforeach()

# ---------------------------------------------------------------------------
# Plots: cmake --build <dir> --target plots
# Runs test_2 (writes plots/*.txt) and plots/plot.py (writes plots/plot_*.png).
# ---------------------------------------------------------------------------

find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET test_2 AND Python3_Interpreter_FOUND)
    add_custom_target(plots
        # test_2 writes to "plots/" relative to the repository root
        COMMAND test_2
        # plot.py reads and writes files relative to the plots/ directory
        COMMAND "${CMAKE_COMMAND}" -E chdir "${FIXEDPOINT_PLOTS_DIR}" "${Python3_EXECUTABLE}" plot.py
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Generating plot data and images in ${FIXEDPOINT_PLOTS_DIR}"
        VERBATIM)
    add_dependencies(plots test_2)
endif()
