#!/usr/bin/env bash
# Build and test script for the Fixedpoint library (wrapper around CMake + CTest).
#
# Usage: ./build.sh [options] [commands...]
#
# Commands (can be combined, e.g. "./build.sh rebuild release test"):
#   (none)     incremental build (Debug: -g -O1)
#   test       build and run all tests (test_2 writes plot data to plots/)
#   rebuild    full rebuild (clean build directory first)
#   release    Release build (-O3 -Ofast -DNDEBUG) instead of Debug
#   plots      build, run test_2 and plots/plot.py -> plots/*.txt + plots/plot_*.png
#   sanitize   build with -fsanitize=undefined,address and run tests (C++20 unless --std given)
#   matrix     g++ and clang++ x C++11/14/17/20/23, -Werror, regular tests (test_<number>) only
#   clean      remove the whole build/ directory
#
# Options:
#   --std N        C++ standard (11, 14, 17, 20, 23; default 23)
#   --cxx NAME     compiler (default: $CXX or g++)
#   -j N           parallel jobs (default: number of CPUs)
#   -v, --verbose  show output of all tests, not only the failed ones
#   -h, --help     this help

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_ROOT="$ROOT/build"

if [ -t 1 ]; then
    C_RED=$'\e[31m'; C_GREEN=$'\e[32m'; C_BLUE=$'\e[34m'; C_RESET=$'\e[0m'
else
    C_RED=""; C_GREEN=""; C_BLUE=""; C_RESET=""
fi

info()  { echo "${C_BLUE}*${C_RESET} $*"; }
ok()    { echo "${C_GREEN}$*${C_RESET}"; }
fail()  { echo "${C_RED}$*${C_RESET}" >&2; }

usage() { sed -n '2,/^$/{s/^# \{0,1\}//;p}' "${BASH_SOURCE[0]}"; }

# ---------------------------------------------------------------------------
# Arguments
# ---------------------------------------------------------------------------

STD=""
CXX_NAME="${CXX:-g++}"
CXX_GIVEN=0
JOBS="$(nproc 2>/dev/null || echo 2)"
VERBOSE=0
DO_TEST=0; DO_REBUILD=0; DO_RELEASE=0; DO_PLOTS=0; DO_SANITIZE=0; DO_MATRIX=0; DO_CLEAN=0

while [ $# -gt 0 ]; do
    case "$1" in
        test)       DO_TEST=1 ;;
        build|rebuild) DO_REBUILD=1 ;;
        release)    DO_RELEASE=1 ;;
        plots)      DO_PLOTS=1 ;;
        sanitize)   DO_SANITIZE=1 ;;
        matrix)     DO_MATRIX=1 ;;
        clean)      DO_CLEAN=1 ;;
        --std)      shift; STD="${1:-}" ;;
        --std=*)    STD="${1#--std=}" ;;
        --cxx)      shift; CXX_NAME="${1:-}"; CXX_GIVEN=1 ;;
        --cxx=*)    CXX_NAME="${1#--cxx=}"; CXX_GIVEN=1 ;;
        -j)         shift; JOBS="${1:-}" ;;
        -j*)        JOBS="${1#-j}" ;;
        -v|--verbose) VERBOSE=1 ;;
        -h|--help)  usage; exit 0 ;;
        *)          fail "Unknown argument: $1"; usage; exit 2 ;;
    esac
    shift
done

if [ -n "$STD" ] && ! [[ "$STD" =~ ^(11|14|17|20|23)$ ]]; then
    fail "Unsupported C++ standard: $STD (use 11, 14, 17, 20 or 23)"
    exit 2
fi

GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
    GENERATOR_ARGS=(-G Ninja)
fi

CTEST_OUTPUT=(--output-on-failure)
[ "$VERBOSE" -eq 1 ] && CTEST_OUTPUT=(-V)

# Regular tests: src/test_<number>.cpp (test_polygon.cpp is the author's scratch file)
REGULAR_TESTS=()
for f in "$ROOT"/src/test_[0-9]*.cpp; do
    [ -e "$f" ] || continue
    REGULAR_TESTS+=("$(basename "$f" .cpp)")
done
REGULAR_TEST_REGEX='^test_[0-9]+$'

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

# configure <build_dir> <cmake args...>
configure() {
    local dir="$1"; shift
    local gen=()
    # The generator can be chosen only for a new build directory
    [ -f "$dir/CMakeCache.txt" ] || gen=("${GENERATOR_ARGS[@]}")
    cmake -S "$ROOT" -B "$dir" "${gen[@]}" "$@" > "$dir/configure.log" 2>&1
    local rc=$?
    if [ $rc -ne 0 ]; then
        cat "$dir/configure.log" >&2
    fi
    rm -f "$dir/configure.log"
    return $rc
}

# build <build_dir> [targets...]
build() {
    local dir="$1"; shift
    local targets=()
    local t
    for t in "$@"; do targets+=(--target "$t"); done
    cmake --build "$dir" -j "$JOBS" "${targets[@]}"
}

# run_tests <build_dir> [ctest args...]
run_tests() {
    local dir="$1"; shift
    (cd "$dir" && ctest "${CTEST_OUTPUT[@]}" "$@")
}

# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

mkdir -p "$ROOT/plots"

if [ "$DO_CLEAN" -eq 1 ]; then
    info "Removing $BUILD_ROOT"
    rm -rf "$BUILD_ROOT"
    if [ $((DO_TEST + DO_REBUILD + DO_RELEASE + DO_PLOTS + DO_SANITIZE + DO_MATRIX)) -eq 0 ]; then
        exit 0
    fi
fi

mkdir -p "$BUILD_ROOT"

if [ "$DO_MATRIX" -eq 1 ]; then
    failed=()
    for cc in g++ clang++; do
        if ! command -v "$cc" >/dev/null 2>&1; then
            fail "$cc not found - skipped"
            failed+=("$cc (not found)")
            continue
        fi
        for s in 11 14 17 20 23; do
            dir="$BUILD_ROOT/matrix-$cc-c++$s"
            info "Matrix: $cc C++$s"
            [ "$DO_REBUILD" -eq 1 ] && rm -rf "$dir"
            mkdir -p "$dir"
            if ! configure "$dir" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER="$cc" \
                    -DFIXEDPOINT_CXX_STANDARD="$s" -DFIXEDPOINT_WERROR=ON; then
                failed+=("$cc c++$s (configure)"); continue
            fi
            if ! build "$dir" "${REGULAR_TESTS[@]}" > "$dir/build.log" 2>&1; then
                cat "$dir/build.log" >&2
                failed+=("$cc c++$s (compilation)"); continue
            fi
            if ! run_tests "$dir" -R "$REGULAR_TEST_REGEX" > "$dir/test.log" 2>&1; then
                cat "$dir/test.log" >&2
                failed+=("$cc c++$s (tests)"); continue
            fi
            ok "  OK"
        done
    done
    if [ ${#failed[@]} -eq 0 ]; then
        ok "Matrix: all configurations passed"
        exit 0
    fi
    fail "Matrix: failed configurations:"
    for f in "${failed[@]}"; do fail "  $f"; done
    exit 1
fi

# Single configuration
if [ "$DO_RELEASE" -eq 1 ]; then BUILD_TYPE=Release; else BUILD_TYPE=Debug; fi
if [ "$DO_SANITIZE" -eq 1 ] && [ -z "$STD" ]; then STD=20; fi

dir_name="$(echo "$BUILD_TYPE" | tr '[:upper:]' '[:lower:]')"
[ "$CXX_GIVEN" -eq 1 ] && dir_name="$dir_name-$(basename "$CXX_NAME")"
[ -n "$STD" ] && dir_name="$dir_name-c++$STD"
[ "$DO_SANITIZE" -eq 1 ] && dir_name="$dir_name-sanitize"
BUILD_DIR="$BUILD_ROOT/$dir_name"

CMAKE_ARGS=(-DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DCMAKE_CXX_COMPILER="$CXX_NAME")
[ -n "$STD" ] && CMAKE_ARGS+=(-DFIXEDPOINT_CXX_STANDARD="$STD")
if [ "$DO_SANITIZE" -eq 1 ]; then
    CMAKE_ARGS+=(-DFIXEDPOINT_SANITIZE=ON)
else
    CMAKE_ARGS+=(-DFIXEDPOINT_SANITIZE=OFF)
fi

if [ "$DO_REBUILD" -eq 1 ]; then
    info "Full rebuild: removing $BUILD_DIR"
    rm -rf "$BUILD_DIR"
fi
mkdir -p "$BUILD_DIR"

info "Configuring $BUILD_TYPE build in ${BUILD_DIR#$ROOT/}"
configure "$BUILD_DIR" "${CMAKE_ARGS[@]}" || { fail "Configuration failed"; exit 1; }

info "Building"
if ! build "$BUILD_DIR"; then
    fail "Build failed"
    exit 1
fi
ok "Build successful (programs in ${BUILD_DIR#$ROOT/}/bin)"

status=0

if [ "$DO_TEST" -eq 1 ] || [ "$DO_SANITIZE" -eq 1 ]; then
    info "Testing"
    if run_tests "$BUILD_DIR"; then
        ok "All tests passed"
    else
        fail "Some tests failed"
        status=1
    fi
fi

if [ "$DO_PLOTS" -eq 1 ]; then
    info "Generating plots"
    if build "$BUILD_DIR" plots; then
        ok "Plots saved to plots/"
    else
        fail "Plot generation failed (is python3 with numpy and matplotlib installed?)"
        status=1
    fi
fi

exit $status
