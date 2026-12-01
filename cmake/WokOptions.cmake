# wok build options.
#
# All defaults are chosen so that `add_subdirectory(external/wok)` in a parent
# project is quiet: tests and -Werror are opt-in unless wok is the top-level
# project.

include_guard(GLOBAL)

if(PROJECT_IS_TOP_LEVEL)
    set(_wok_werror_default ON)
else()
    set(_wok_werror_default OFF)
endif()

# This public source snapshot ships the library only.  Tests, examples, and
# the structural checks live in the private development repository.
set(_wok_build_tests_default OFF)

set(_wok_debug_default OFF)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(_wok_debug_default ON)
endif()

option(WOK_WITH_CUDA "Build the optional CUDA backend (requires nvcc)" OFF)
option(WOK_BUILD_TESTS "Build wok_tests and register the ctest suites" ${_wok_build_tests_default})
option(WOK_BUILD_EXAMPLES "Build the standalone programs in examples/" ${_wok_build_tests_default})
option(WOK_SANITIZE "Enable AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
option(WOK_WERROR "Treat warnings as errors on wok's own targets" ${_wok_werror_default})
option(WOK_DEBUG_CHECKS "Define WOK_DEBUG (asserts and invariant checks)" ${_wok_debug_default})
option(WOK_ARENA_GUARDS "Add guard bands to owning arenas (uses extra capacity)" OFF)
option(WOK_CUDA_STRICT_FP "Pass --fmad=false to nvcc for CPU/CUDA parity" ON)

if(WOK_SANITIZE AND WOK_WITH_CUDA)
    message(WARNING
        "WOK_SANITIZE=ON with WOK_WITH_CUDA=ON is not supported by ASan. "
        "Use a CPU-only sanitizer preset and compute-sanitizer for CUDA runs.")
endif()

unset(_wok_build_tests_default)
unset(_wok_werror_default)
unset(_wok_debug_default)
