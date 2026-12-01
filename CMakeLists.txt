cmake_minimum_required(VERSION 3.21)

project(wok
    VERSION 0.1.0
    DESCRIPTION "Modular C99 + CUDA numerical core"
    LANGUAGES C)

# Keep the parent's cache clean when wok is added with add_subdirectory().
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(WokOptions)
include(WokFlags)

# Fail early if WOK_SANITIZE is on but the toolchain cannot link the ASan
# runtime.  Some compiler wrappers accept the flags and then silently omit the
# runtime, which would make a "sanitized" test run meaningless.
if(WOK_SANITIZE)
    include(CheckCSourceCompiles)
    set(_wok_saved_required_flags "${CMAKE_REQUIRED_FLAGS}")
    set(CMAKE_REQUIRED_FLAGS "-fsanitize=address -fno-omit-frame-pointer")
    check_c_source_compiles("int main(void) { return 0; }" WOK_ASAN_RUNTIME_LINKS)
    set(CMAKE_REQUIRED_FLAGS "${_wok_saved_required_flags}")
    unset(_wok_saved_required_flags)
    if(NOT WOK_ASAN_RUNTIME_LINKS)
        message(FATAL_ERROR
            "WOK_SANITIZE=ON, but the compiler cannot link the AddressSanitizer "
            "runtime. Use GCC/Clang with libasan/compiler-rt installed, or "
            "configure with -DWOK_SANITIZE=OFF.")
    endif()
endif()

# ---------------------------------------------------------------------------
# Optional CUDA language.  A CPU-only machine must never need nvcc, so this is
# the only place CUDA is enabled.
# ---------------------------------------------------------------------------
if(WOK_WITH_CUDA)
    include(CheckLanguage)
    check_language(CUDA)
    if(NOT CMAKE_CUDA_COMPILER)
        message(FATAL_ERROR
            "WOK_WITH_CUDA=ON, but no CUDA compiler was found. "
            "Install the CUDA toolkit or configure with -DWOK_WITH_CUDA=OFF.")
    endif()
    # Set the default before enable_language: enabling CUDA pre-populates the
    # cache with the compiler's default architecture, so a check afterwards
    # would never run.
    if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
        set(CMAKE_CUDA_ARCHITECTURES 89 CACHE STRING
            "CUDA architectures as a list such as 75;89 (native needs CMake 3.24+)")
    endif()
    enable_language(CUDA)
endif()

# ---------------------------------------------------------------------------
# Core library
#
# Sources are listed explicitly (no GLOB) so adding a module is a conscious
# edit.  Phase 0 ships one placeholder translation unit; tutorial 01 replaces
# it and appends src/core/*.c as modules land.
# ---------------------------------------------------------------------------
set(WOK_SOURCES
    src/core/status.c
    src/core/platform.c
    src/core/timer.c
    src/core/rng.c
    src/core/runtime.c
    src/core/version.c
    src/mem/arena.c
    src/dtype/dtype.c
    src/tensor/tensor.c
    src/tensor/ops_cpu.c
    src/parity/compare.c
    src/parity/golden.c
    src/bench/harness.c
    src/bench/device_table.c)

add_library(wok STATIC ${WOK_SOURCES})
add_library(wok::wok ALIAS wok)

set_target_properties(wok PROPERTIES
    POSITION_INDEPENDENT_CODE ON)

target_include_directories(wok
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)

wok_set_c_flags(wok)
wok_set_debug_definition(wok)

if(WOK_ARENA_GUARDS)
    target_compile_definitions(wok PUBLIC WOK_ARENA_GUARDS)
endif()

# fabs() and friends live in libm on glibc; propagate it to consumers.
target_link_libraries(wok PUBLIC m)

# ---------------------------------------------------------------------------
# Optional CUDA backend.  wok_cuda is a leaf: its .cu files may use the shim
# and wokBasic-level types, but never call libwok symbols.
# ---------------------------------------------------------------------------
if(WOK_WITH_CUDA)
    find_package(CUDAToolkit REQUIRED)

    set(WOK_CUDA_SOURCES
        cuda/src/cuda_runtime_probe.cu
        cuda/src/cuda_mem.cu
        cuda/src/cuda_ops.cu)

    foreach(_cuda_source IN LISTS WOK_CUDA_SOURCES)
        if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_cuda_source}")
            message(FATAL_ERROR
                "WOK_WITH_CUDA=ON, but ${_cuda_source} does not exist yet. "
                "The CUDA backend is implemented in Phase 4 (tutorial 08).")
        endif()
    endforeach()

    add_library(wok_cuda STATIC ${WOK_CUDA_SOURCES})

    set_target_properties(wok_cuda PROPERTIES
        CUDA_STANDARD 17
        CUDA_STANDARD_REQUIRED ON
        CUDA_SEPARABLE_COMPILATION OFF
        POSITION_INDEPENDENT_CODE ON)

    target_include_directories(wok_cuda
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/cuda/include>
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include)

    target_link_libraries(wok_cuda PUBLIC CUDA::cudart)
    target_compile_definitions(wok_cuda PUBLIC WOK_WITH_CUDA)
    wok_set_debug_definition(wok_cuda)

    if(CMAKE_CUDA_COMPILER_ID STREQUAL "NVIDIA")
        # Keep --fmad=false before the warning flags: nvcc's -Werror takes an
        # optional value and would otherwise consume the next option.
        if(WOK_CUDA_STRICT_FP)
            # Parity builds must not contract multiply+add into FMA.
            target_compile_options(wok_cuda PRIVATE
                $<$<COMPILE_LANGUAGE:CUDA>:--fmad=false>)
        endif()
        target_compile_options(wok_cuda PRIVATE
            $<$<COMPILE_LANGUAGE:CUDA>:-Wall>
            $<$<COMPILE_LANGUAGE:CUDA>:-Wextra>)
        if(WOK_WERROR)
            # nvcc's bare -Werror consumes the next token (such as -MD) as a
            # warning kind, so forward it to the host compiler instead.
            target_compile_options(wok_cuda PRIVATE
                $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=-Werror>)
        endif()
    endif()

    # Consumers of libwok see the shim header and the WOK_WITH_CUDA switch.
    target_include_directories(wok
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/cuda/include>)
    target_compile_definitions(wok PUBLIC WOK_WITH_CUDA)
    target_link_libraries(wok PUBLIC wok_cuda)
endif()

# ---------------------------------------------------------------------------
# Examples.  Only built for the top-level project by default; a submodule
# consumer gets the library and nothing else.
# ---------------------------------------------------------------------------
if(WOK_BUILD_EXAMPLES)
    set(_wok_examples
        basic
        test
        arena
        dtype
        tensor
        parity
        bench)

    foreach(_example IN LISTS _wok_examples)
        add_executable(wok_example_${_example} examples/${_example}.c)
        target_link_libraries(wok_example_${_example} PRIVATE wok::wok)
        wok_set_c_flags(wok_example_${_example})
        wok_enable_sanitizer_link(wok_example_${_example})
    endforeach()
    unset(_example)
    unset(_wok_examples)
endif()

# ---------------------------------------------------------------------------
# Tests.  Only built for the top-level project by default; a submodule
# consumer gets the library and nothing else.
# ---------------------------------------------------------------------------
if(WOK_BUILD_TESTS)
    enable_testing()

    # The header self-sufficiency check needs a C++ compiler.  Enabling CXX
    # here (not in project()) keeps submodule consumers C-only.
    enable_language(CXX)

    # Test translation units are discovered so adding a suite file does not
    # require a CMake edit.  Suite *registration* below stays explicit.
    file(GLOB_RECURSE WOK_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/parity/*.c")

    add_executable(wok_tests
        tests/test_main.c
        ${WOK_TEST_SOURCES})

    target_link_libraries(wok_tests PRIVATE wok::wok)
    wok_set_c_flags(wok_tests)
    wok_enable_sanitizer_link(wok_tests)

    # Parity tests read committed goldens and write scratch files.  Both
    # directories are compile-time definitions so no test hard-codes a path.
    set(WOK_TEST_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    set(WOK_TEST_TMP_DIR "${CMAKE_CURRENT_BINARY_DIR}/test_tmp")
    file(MAKE_DIRECTORY "${WOK_TEST_TMP_DIR}")
    target_compile_definitions(wok_tests PRIVATE
        "WOK_TEST_DATA_DIR=\"${WOK_TEST_DATA_DIR}\""
        "WOK_TEST_TMP_DIR=\"${WOK_TEST_TMP_DIR}\"")

    # One ctest entry per suite.  Suites report exit 77 (SKIP) until their
    # implementation lands, so "not written yet" never looks like a pass.
    set(WOK_TEST_SUITES
        basic
        test
        arena
        dtype
        tensor
        parity
        bench
        cuda_parity)

    set(_wok_suite_tests)
    foreach(_suite IN LISTS WOK_TEST_SUITES)
        add_test(NAME "wok.${_suite}" COMMAND wok_tests "${_suite}")
        list(APPEND _wok_suite_tests "wok.${_suite}")
    endforeach()
    set_tests_properties(${_wok_suite_tests} PROPERTIES SKIP_RETURN_CODE 77)

    # Structural checks run as script-mode CMake tests.
    add_test(NAME wok.check_headers
        COMMAND "${CMAKE_COMMAND}"
            "-DWOK_INCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include"
            "-DWOK_C_COMPILER=${CMAKE_C_COMPILER}"
            "-DWOK_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DWOK_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/check_headers"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/scripts/check_headers.cmake")

    add_test(NAME wok.check_policy
        COMMAND "${CMAKE_COMMAND}"
            "-DWOK_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/scripts/check_policy.cmake")

    # Submodule consumption: build a scratch parent project that adds wok with
    # add_subdirectory() and links wok::wok.
    add_test(NAME wok.check_consumer
        COMMAND "${CMAKE_COMMAND}"
            "-DWOK_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DWOK_C_COMPILER=${CMAKE_C_COMPILER}"
            "-DWOK_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/check_consumer"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/scripts/check_consumer.cmake")
endif()
