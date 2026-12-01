# Per-target compile/link flags for wok.
#
# Never use add_compile_options() or set(CMAKE_C_FLAGS ...) here: wok is meant
# to be consumed with add_subdirectory(), and global flags would reconfigure
# the parent project.

include_guard(GLOBAL)

# Apply the C99 contract, warnings, POSIX feature macro and sanitizer compile
# flags to one of wok's own targets.
function(wok_set_c_flags target)
    set_target_properties(${target} PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)

    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if(WOK_WERROR)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    # -std=c99 (extensions off) hides clock_gettime, posix_memalign, setenv and
    # mkstemp.  Keep this PRIVATE so consumers choose their own POSIX level.
    if(UNIX)
        target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    endif()

    if(WOK_SANITIZE)
        if(NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
            message(FATAL_ERROR "WOK_SANITIZE=ON requires GCC or Clang")
        endif()
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -g)
    endif()
endfunction()

# Sanitizer runtime flags belong on executables (and shared libraries), not on
# static archives.  Call this for wok_tests / tools.
function(wok_enable_sanitizer_link target)
    if(WOK_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_link_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer)
    endif()
endfunction()

# WOK_DEBUG is PUBLIC because public headers may contain inline assertions.
# It is enabled by WOK_DEBUG_CHECKS or by the Debug configuration.  Debug-only
# data must stay out of public struct layouts (see plan/STRUCTURE.md).
function(wok_set_debug_definition target)
    target_compile_definitions(${target} PUBLIC
        $<$<OR:$<BOOL:${WOK_DEBUG_CHECKS}>,$<CONFIG:Debug>>:WOK_DEBUG>)
endfunction()
