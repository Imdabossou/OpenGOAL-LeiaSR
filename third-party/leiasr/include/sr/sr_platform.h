/**
 * @file sr_platform.h
 * @brief Platform detection, calling conventions, and native handle types.
 *
 * This header provides compile-time platform detection macros, calling
 * convention abstractions, and typedefs for platform-specific native
 * window and monitor handles. It must be included (directly or transitively)
 * before any other sr header.
 *
 * Supported platforms:
 *  - Windows (MSVC, MinGW)
 *  - Linux (GCC, Clang)
 *  - macOS (Clang, GCC)
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_platform Platform
 * @ingroup sr_c_api
 * @brief Platform detection, calling conventions, and native handle types.
 * @{
 */

#ifndef SR_PLATFORM_H
#define SR_PLATFORM_H

#include <stdint.h>
#include <stddef.h>

/* ------------------------------------------------------------------ */
/* Platform detection                                                  */
/* ------------------------------------------------------------------ */

/**
 * @def SR_PLATFORM_WINDOWS
 * @brief Defined to 1 when compiling on Microsoft Windows.
 */

/**
 * @def SR_PLATFORM_LINUX
 * @brief Defined to 1 when compiling on Linux (excludes Android).
 */

/**
 * @def SR_PLATFORM_MACOS
 * @brief Defined to 1 when compiling on Apple macOS.
 */

#if defined(_WIN32) || defined(_WIN64)
    #define SR_PLATFORM_WINDOWS 1
    #define SR_PLATFORM_LINUX   0
    #define SR_PLATFORM_MACOS   0
#elif defined(__APPLE__) && defined(__MACH__)
    #define SR_PLATFORM_WINDOWS 0
    #define SR_PLATFORM_LINUX   0
    #define SR_PLATFORM_MACOS   1
#elif defined(__linux__)
    #define SR_PLATFORM_WINDOWS 0
    #define SR_PLATFORM_LINUX   1
    #define SR_PLATFORM_MACOS   0
#else
    #error "Unsupported platform"
#endif

/* ------------------------------------------------------------------ */
/* Calling convention                                                  */
/* ------------------------------------------------------------------ */

/**
 * @def SR_CALL
 * @brief Calling convention applied to all public API functions.
 *
 * On Windows this pins @c __cdecl explicitly. The default C convention
 * on MSVC is a build setting (@c /Gd, @c /Gz, @c /Gr), so an application
 * compiled with a non-default convention would otherwise see the public
 * functions and dispatch-table function pointers under the wrong
 * convention and corrupt the stack on every call. Pinning @c __cdecl
 * makes the ABI independent of the consumer's compiler flags; it is the
 * same convention the runtime is built with, so it does not reintroduce
 * the name decoration that ruled out @c __stdcall for the bootstrap
 * symbols.
 *
 * On all other platforms there is a single C calling convention, so the
 * macro expands to nothing.
 */
#if SR_PLATFORM_WINDOWS
    #define SR_CALL __cdecl
#else
    #define SR_CALL
#endif

/* ------------------------------------------------------------------ */
/* Inline hint                                                         */
/* ------------------------------------------------------------------ */

/**
 * @def SR_INLINE
 * @brief Portable static-inline qualifier for header-only helpers.
 */
#define SR_INLINE static inline

/* ------------------------------------------------------------------ */
/* Deprecation                                                         */
/* ------------------------------------------------------------------ */

/**
 * @def SR_DEPRECATED(msg)
 * @brief Marks a declaration as deprecated with a human-readable message.
 *
 * Example:
 * @code
 * SR_DEPRECATED("Use srFooV2 instead") void srFoo(void);
 * @endcode
 */
#if defined(_MSC_VER)
    #define SR_DEPRECATED(msg) __declspec(deprecated(msg))
#elif defined(__GNUC__) || defined(__clang__)
    #define SR_DEPRECATED(msg) __attribute__((deprecated(msg)))
#else
    #define SR_DEPRECATED(msg)
#endif

/* ------------------------------------------------------------------ */
/* Native handle types                                                 */
/* ------------------------------------------------------------------ */

/**
 * @typedef SrNativeWindowHandle
 * @brief Opaque, platform-specific native window handle.
 *
 * | Platform | Underlying type |
 * |----------|----------------|
 * | Windows  | @c HWND (@c void*) |
 * | macOS    | @c NSWindow* (@c void*) |
 * | Linux    | X11 @c Window (@c unsigned @c long) |
 */
#if SR_PLATFORM_WINDOWS || SR_PLATFORM_MACOS
typedef void* SrNativeWindowHandle;
#elif SR_PLATFORM_LINUX
typedef unsigned long SrNativeWindowHandle;
#endif

/**
 * @typedef SrNativeMonitorHandle
 * @brief Opaque, platform-specific native monitor / display handle.
 *
 * | Platform | Underlying type |
 * |----------|----------------|
 * | Windows  | @c HMONITOR (@c void*) |
 * | macOS    | @c CGDirectDisplayID (@c uint32_t) |
 * | Linux    | X11 / RandR output id (@c unsigned @c long) |
 */
#if SR_PLATFORM_WINDOWS
typedef void* SrNativeMonitorHandle;
#elif SR_PLATFORM_MACOS
typedef uint32_t SrNativeMonitorHandle;
#elif SR_PLATFORM_LINUX
typedef unsigned long SrNativeMonitorHandle;
#endif

/** @} */ /* sr_c_platform */

#endif /* SR_PLATFORM_H */
