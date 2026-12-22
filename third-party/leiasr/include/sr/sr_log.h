/**
 * @file sr_log.h
 * @brief SDK logging configuration and injection.
 *
 * By default the SDK writes diagnostic messages to an internal log
 * sink. Applications can redirect all SDK log output to their own
 * logging system by registering a callback with
 * @ref srSetLogCallback. The @ref srLog function allows applications
 * to inject their own messages into the SDK's log stream so that all
 * output can be viewed in a single, unified timeline.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_log Logging
 * @ingroup sr_c_api
 * @brief SDK logging configuration and injection.
 * @{
 */

#ifndef SR_LOG_H
#define SR_LOG_H

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Log levels                                                          */
/* ------------------------------------------------------------------ */

/**
 * @enum SrLogLevel
 * @brief Severity levels for log messages.
 *
 * Levels are ordered from most severe to least severe. When a
 * callback is registered it receives messages at all levels;
 * filtering by severity is the responsibility of the application.
 */
typedef enum SrLogLevel {
    /**
     * An unrecoverable or critical error that likely prevents further
     * correct operation.
     */
    SR_LOG_LEVEL_ERROR   = 0,

    /**
     * A condition that is unexpected but non-fatal.  The SDK can
     * continue, but behaviour may be degraded.
     */
    SR_LOG_LEVEL_WARNING = 1,

    /**
     * General informational messages about SDK lifecycle and state
     * transitions.
     */
    SR_LOG_LEVEL_INFO    = 2,

    /**
     * Verbose diagnostic output intended for debugging.
     */
    SR_LOG_LEVEL_DEBUG   = 3,

    /** @internal Force 32-bit enum width. */
    SR_LOG_LEVEL_MAX_ENUM = 0x7FFFFFFF
} SrLogLevel;

/* ------------------------------------------------------------------ */
/* Callback typedef                                                    */
/* ------------------------------------------------------------------ */

/**
 * @typedef PFN_srLogCallback
 * @brief Prototype for application-supplied log callback functions.
 *
 * The callback may be invoked from any thread. Implementations must
 * be thread-safe and should return quickly to avoid stalling SDK
 * internal operations.
 *
 * @param level    The severity level of the message.
 * @param message  A null-terminated UTF-8 string. The pointer is
 *                 only valid for the duration of the callback
 *                 invocation.
 * @param userData The opaque pointer that was provided when the
 *                 callback was registered via @ref srSetLogCallback.
 */
typedef void (SR_CALL *PFN_srLogCallback)(SrLogLevel level,
                                  const char* message,
                                  void* userData);

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Register a callback to capture all SDK log output.
 *
 * Only one log callback may be active per instance at a time.
 * Calling this function replaces any previously registered callback.
 * Pass @c NULL for @p callback to remove the current callback and
 * revert to the default internal logging behaviour.
 *
 * Once registered, the callback receives every log message emitted
 * by the SDK for the lifetime of @p instance (or until replaced).
 * Messages originating from @ref srLog are also forwarded to the
 * callback.
 *
 * @param instance  A valid SR instance handle.
 * @param callback  The log callback function, or @c NULL to remove
 *                  the current callback.
 * @param userData  An opaque pointer forwarded to @p callback on each
 *                  invocation. May be @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is invalid.
 *
 * @note Setting a callback does not suppress the SDK's default log
 *       file output. Both the file and the callback receive all
 *       messages.
 */
SrResult SR_CALL srSetLogCallback(SrInstance instance,
                                  PFN_srLogCallback callback,
                                  void* userData);

/**
 * @brief Inject a message into the SDK's log system.
 *
 * The message is processed identically to messages generated
 * internally by the SDK: it is written to the log file and forwarded
 * to the registered log callback (if any). This allows application
 * and SDK messages to appear interleaved in chronological order for
 * unified diagnostics.
 *
 * @param instance  A valid SR instance handle.
 * @param level     The severity level for the message.
 * @param message   A null-terminated UTF-8 string to log. Must not
 *                  be @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p message is @c NULL.
 */
SrResult SR_CALL srLog(SrInstance instance,
                       SrLogLevel level,
                       const char* message);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_log */

#endif /* SR_LOG_H */
