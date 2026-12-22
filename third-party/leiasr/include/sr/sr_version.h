/**
 * @file sr_version.h
 * @brief API version macros for compile-time and run-time version checks.
 *
 * Versions are packed into a single @c uint64_t using the layout:
 *
 * @verbatim
 *   Bits 63..48  major  (16 bits, 0 - 65535)
 *   Bits 47..32  minor  (16 bits, 0 - 65535)
 *   Bits 31.. 0  patch  (32 bits, 0 - 4294967295)
 * @endverbatim
 *
 * Use @ref SR_MAKE_VERSION to construct a version value and the
 * extraction macros to decompose one.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_version Version
 * @ingroup sr_c_api
 * @brief API version macros for compile-time and run-time version checks.
 * @{
 */

#ifndef SR_VERSION_H
#define SR_VERSION_H
#include <stdint.h>

#include "sr_platform.h"

/* ------------------------------------------------------------------ */
/* Version packing / unpacking                                         */
/* ------------------------------------------------------------------ */

/**
 * @def SR_MAKE_VERSION(major, minor, patch)
 * @brief Pack three version components into a single @c uint64_t.
 *
 * @param major Major version number (0 - 65535).
 * @param minor Minor version number (0 - 65535).
 * @param patch Patch version number (0 - 4294967295).
 * @return A @c uint64_t encoding of the version triple.
 */
#define SR_MAKE_VERSION(major, minor, patch) \
    ((uint64_t)(major) << 48 | (uint64_t)(minor) << 32 | (uint64_t)(patch))

/**
 * @def SR_VERSION_MAJOR(v)
 * @brief Extract the major component from a packed version value.
 * @param v A packed version produced by @ref SR_MAKE_VERSION.
 * @return The major version number as a @c uint64_t.
 */
#define SR_VERSION_MAJOR(v) (((uint64_t)(v) >> 48) & 0xFFFFu)

/**
 * @def SR_VERSION_MINOR(v)
 * @brief Extract the minor component from a packed version value.
 * @param v A packed version produced by @ref SR_MAKE_VERSION.
 * @return The minor version number as a @c uint64_t.
 */
#define SR_VERSION_MINOR(v) (((uint64_t)(v) >> 32) & 0xFFFFu)

/**
 * @def SR_VERSION_PATCH(v)
 * @brief Extract the patch component from a packed version value.
 * @param v A packed version produced by @ref SR_MAKE_VERSION.
 * @return The patch version number as a @c uint64_t.
 */
#define SR_VERSION_PATCH(v) ((uint64_t)(v) & 0xFFFFFFFFu)

/* ------------------------------------------------------------------ */
/* Well-known API versions                                             */
/* ------------------------------------------------------------------ */

/**
 * @def SR_API_VERSION_1_0
 * @brief The packed version value for API version 1.0.0.
 */
#define SR_API_VERSION_1_0 SR_MAKE_VERSION(1, 0, 0)

/**
 * @def SR_CURRENT_API_VERSION
 * @brief The API version that this header set corresponds to.
 *
 * Clients pass this value in their create-info structures so that the
 * runtime can detect version mismatches and apply compatibility shims.
 */
#define SR_CURRENT_API_VERSION SR_API_VERSION_1_0

/** @} */ /* sr_c_version */

#endif /* SR_VERSION_H */
