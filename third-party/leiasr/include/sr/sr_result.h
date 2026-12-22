/**
 * @file sr_result.h
 * @brief Result codes returned by all SR API functions.
 *
 * Every public API function returns an @ref SrResult value. Non-negative
 * values indicate success (possibly with informational status), while
 * negative values indicate errors. Use the @ref SR_SUCCEEDED and
 * @ref SR_FAILED convenience macros for quick checks.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_result Result Codes
 * @ingroup sr_c_api
 * @brief Result codes returned by all SR API functions.
 * @{
 */

#ifndef SR_RESULT_H
#define SR_RESULT_H

#include "sr_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Result codes                                                        */
/* ------------------------------------------------------------------ */

/**
 * @enum SrResult
 * @brief Enumeration of all result/error codes.
 *
 * Values >= 0 represent success or informational status.
 * Values <  0 represent errors.
 */
typedef enum SrResult {
    /** The operation completed successfully. */
    SR_SUCCESS                          =   0,

    /** The operation timed out before completing. */
    SR_TIMEOUT                          =   1,

    /** No event is available at this time (non-blocking poll). */
    SR_EVENT_UNAVAILABLE                =   2,

    /**
     * The operation completed, but the runtime declined to act and returned the
     * caller's input unchanged.
     *
     * Distinct from @ref SR_SUCCESS on purpose: for an operation whose "no
     * change" answer is a legitimate result, returning success would make
     * "the runtime could not do this" indistinguishable from "there was nothing
     * to do," and a silently inert call is invisible to the caller.
     *
     * Non-negative, so @ref SR_SUCCEEDED remains true -- this is an outcome,
     * not a failure.
     */
    SR_DECLINED                         =   3,

    /**
     * The operation completed, but the caller's array was too small to hold
     * every element, so only the first @c count were written (the Vulkan
     * convention for enumerations). Non-negative: an outcome, not a failure.
     */
    SR_INCOMPLETE                       =   4,

    /** A required parameter failed validation (for example, NULL pointer). */
    SR_ERROR_VALIDATION_FAILURE         =  -1,

    /** An internal runtime error occurred. */
    SR_ERROR_RUNTIME_FAILURE            =  -2,

    /** A memory allocation failed. */
    SR_ERROR_OUT_OF_MEMORY              =  -3,

    /** The SR runtime library could not be loaded or contacted. */
    SR_ERROR_RUNTIME_UNAVAILABLE        =  -4,

    /** The requested device is not present or not responding. */
    SR_ERROR_DEVICE_NOT_AVAILABLE       =  -5,

    /** The supplied handle is invalid or has been destroyed. */
    SR_ERROR_HANDLE_INVALID             =  -6,

    /** No matching display could be found. */
    SR_ERROR_DISPLAY_NOT_FOUND          =  -7,

    /** The requested feature is not supported on this device. */
    SR_ERROR_FEATURE_NOT_SUPPORTED      =  -8,

    /** The graphics device has been lost and must be recreated. */
    SR_ERROR_GRAPHICS_DEVICE_LOST       =  -9,

    /** The called function is not supported by this runtime. */
    SR_ERROR_FUNCTION_UNSUPPORTED       = -10,

    /** The API version requested is not supported by this runtime. */
    SR_ERROR_API_VERSION_UNSUPPORTED    = -11,

    /** The lens hardware is not available. */
    SR_ERROR_LENS_NOT_AVAILABLE         = -12,

    /**
     * The connection to the SR platform is down (for example, the SR Service was
     * restarted), so the call cannot answer with current data. Destroying
     * and recreating the instance and its objects always recovers. A
     * runtime whose client reconnects on its own (re-reading the service's
     * port and re-registering the instance's objects, streams and lens
     * preference) answers the same call again once it has. This is distinct from
     * the viewer's eyes merely not being tracked, which is not an error.
     */
    SR_ERROR_PLATFORM_DISCONNECTED      = -13,

    /**
     * The process may not change what was asked: e.g. its user cannot write
     * the SR device's configuration. Reserved for a future multi-viewer
     * extension; no function in this release returns it.
     */
    SR_ERROR_ACCESS_DENIED              = -14,

    /**
     * The SR platform libraries loaded in this process come from different
     * builds, for example, during a platform install. Retry later.
     */
    SR_ERROR_PLATFORM_MISMATCH          = -15,

    /**
     * The SR platform will not release the requested entitlement key: no
     * connected Leia display controller passed authentication with the SR
     * Service, or the key belongs to a key space this runtime does not hold
     * (@c srUnwrapEntitlementKey, sr_entitlement.h).  The next free value is
     * -17.
     */
    SR_ERROR_NOT_ENTITLED               = -16,

    /**
     * @brief Force the enum to 32-bit width.
     * @internal Not a valid result value.
     */
    SR_RESULT_MAX_ENUM                  = 0x7FFFFFFF
} SrResult;

/* ------------------------------------------------------------------ */
/* Convenience macros                                                  */
/* ------------------------------------------------------------------ */

/**
 * @def SR_SUCCEEDED(result)
 * @brief Evaluates to true (non-zero) when @p result indicates success.
 * @param result An @ref SrResult value.
 */
#define SR_SUCCEEDED(result) ((result) >= 0)

/**
 * @def SR_FAILED(result)
 * @brief Evaluates to true (non-zero) when @p result indicates an error.
 * @param result An @ref SrResult value.
 */
#define SR_FAILED(result)    ((result) < 0)

/* ------------------------------------------------------------------ */
/* Utility functions                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Return a human-readable string for the given result code.
 *
 * The returned pointer refers to a static string literal and must not
 * be freed by the caller. If @p result is not a recognised value the
 * function returns @c "SR_UNKNOWN".
 *
 * @param result The result code to convert.
 * @return A null-terminated C string describing the result code.
 */
const char* SR_CALL srResultToString(SrResult result);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_result */

#endif /* SR_RESULT_H */
