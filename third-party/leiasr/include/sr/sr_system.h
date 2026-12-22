/**
 * @file sr_system.h
 * @brief System event monitoring (device connect/disconnect, lens
 *        state, user presence, etc.).
 *
 * The system monitor subsystem delivers asynchronous notifications about
 * hardware and environment changes. Applications register one or more
 * callbacks via @ref srSystemMonitorAddCallback and receive
 * @ref SrSystemEvent structures whenever a relevant state transition
 * occurs.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_system System Events
 * @ingroup sr_c_api
 * @brief System event monitoring (device connect/disconnect, lens
 * @{
 */

#ifndef SR_SYSTEM_H
#define SR_SYSTEM_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Event types                                                         */
/* ------------------------------------------------------------------ */

/**
 * @enum SrEventType
 * @brief Classification of system events.
 */
typedef enum SrEventType {
    /** Informational message; no action required. */
    SR_EVENT_TYPE_INFO                   =  0,

    /**
     * The connection to the SR platform was lost (for example, the SR Service
     * restarted). The runtime reconnects on its own and re-registers
     * the instance's objects, lens preference and callbacks; calls that
     * need the service return @ref SR_ERROR_PLATFORM_DISCONNECTED until
     * it has. Releasing all SR handles and re-initialising still works
     * but is no longer required.
     */
    SR_EVENT_TYPE_CONTEXT_INVALID        =  1,

    /**
     * The SR runtime is unavailable.  Stereoscopic rendering cannot
     * proceed until @ref SR_EVENT_TYPE_SR_RESTORED is received.
     */
    SR_EVENT_TYPE_SR_UNAVAILABLE         =  2,

    /**
     * The SR runtime has been restored after a previous
     * @ref SR_EVENT_TYPE_SR_UNAVAILABLE event.
     */
    SR_EVENT_TYPE_SR_RESTORED            =  3,

    /** The USB connection to the device has been lost. */
    SR_EVENT_TYPE_USB_NOT_CONNECTED      =  4,

    /** The USB connection to the device has been established. */
    SR_EVENT_TYPE_USB_CONNECTED          =  5,

    /** The SR display is no longer detected by the OS. */
    SR_EVENT_TYPE_DISPLAY_NOT_CONNECTED  =  6,

    /** The SR display has been detected by the OS. */
    SR_EVENT_TYPE_DISPLAY_CONNECTED      =  7,

    /**
     * The display is in a duplicated / mirrored desktop configuration,
     * which prevents correct interlacing.
     */
    SR_EVENT_TYPE_DUPLICATED             =  8,

    /**
     * A previously reported duplicate-display condition has been
     * resolved.
     */
    SR_EVENT_TYPE_DUPLICATED_RESOLVED    =  9,

    /**
     * The display is running at a non-native resolution, which may
     * degrade interlacing quality.
     */
    SR_EVENT_TYPE_NON_NATIVE_RESOLUTION  = 10,

    /**
     * A previously reported non-native resolution condition has been
     * resolved.
     */
    SR_EVENT_TYPE_NON_NATIVE_RES_RESOLVED = 11,

    /**
     * The SR device is fully initialised and ready for use.
     */
    SR_EVENT_TYPE_DEVICE_READY           = 12,

    /**
     * The SR device has been disconnected. The application should
     * stop weaving until @ref SR_EVENT_TYPE_DEVICE_READY is received
     * again.
     */
    SR_EVENT_TYPE_DEVICE_DISCONNECTED    = 13,

    /** The lightfield lens has been switched on. */
    SR_EVENT_TYPE_LENS_ON                = 14,

    /** The lightfield lens has been switched off. */
    SR_EVENT_TYPE_LENS_OFF               = 15,

    /**
     * A user (face) has been detected by the eye-tracking camera.
     *
     * Machine-wide: with several SR displays it means "some display's
     * tracker sees a face". From the SR Service that publishes
     * @ref SR_EVENT_TYPE_DISPLAY_USER_PRESENCE on, it is raised when the
     * first tracker finds a face, and @ref SR_EVENT_TYPE_USER_LOST when the
     * last one loses it; an older service follows the active display's
     * tracker alone. Use @ref SR_EVENT_TYPE_DISPLAY_USER_PRESENCE to tell
     * displays apart.
     */
    SR_EVENT_TYPE_USER_FOUND             = 16,

    /**
     * No eye tracker sees a face any more (see @ref SR_EVENT_TYPE_USER_FOUND).
     * A paused tracker (no application using it) counts as seeing none.
     */
    SR_EVENT_TYPE_USER_LOST              = 17,

    /**
     * The set of connected monitors, their modes or their positions changed
     * (a monitor plugged, unplugged or reconfigured), or the SR devices the
     * service publishes, or which of them is active, changed: a device's FPC
     * authenticated, or withdrawn (unplugged, or its USB hub powered down
     * by display sleep), turns its display between
     * @ref SR_DISPLAY_CONFIDENCE_EDID_ONLY and
     * @ref SR_DISPLAY_CONFIDENCE_FPC_VERIFIED with no monitor changing
     * (Linux and macOS runtimes up to 1.39.0 rc4 raised it for monitors
     * only; there, poll @ref srEnumerateDisplays while a display is EDID only).
     * Re-run @ref srEnumerateDisplays and @ref srEnumerateMonitors and
     * re-read the display handles' properties (@ref srDisplayGetLocation).
     * Raised by the runtime itself, within about 2 s, not by the SR Service;
     * the message names the source (Windows, DRM/KMS on Linux, Quartz on
     * macOS).
     *
     * Do not cache a @c platformHandle across this event: on macOS it is a
     * @c CGDirectDisplayID, which can change when a display reconnects or
     * the machine sleeps (an HMONITOR on Windows and a DRM connector id on
     * Linux can too, after a replug).  The stable key for a monitor is its
     * EDID triple (vendor, product, serial), plus the FPC serial for an SR
     * display; re-enumerate after the event and re-join on those.
     */
    SR_EVENT_TYPE_DISPLAY_TOPOLOGY_CHANGED = 18,
    /* 19 = SR_EVENT_TYPE_WEAVER_REFRESH_DUE (Linux line, window motion); 20 =
     * SR_EVENT_TYPE_DISPLAY_USER_PRESENCE. The next free event type is 21. */

    /**
     * A woven window is being moved by the compositor and the weaver's
     * move sync needs a fresh frame for the new position (Linux, a weaver
     * bound to a Wayland surface; see @ref sr_weaver_motion).  An
     * application that renders on demand should present one frame; one that
     * presents continuously can ignore it.  Raised by the runtime itself at
     * the display's refresh cadence while the move lasts.
     */
    SR_EVENT_TYPE_WEAVER_REFRESH_DUE     = 19,

    /**
     * One SR display's eye tracker found or lost a face (Windows and Linux). The
     * message is exactly
     * @code display=<displayId> serial=<serial> present=<0|1> @endcode
     * with @c displayId in decimal, as @ref srEnumerateDisplays reports it
     * to this instance (0 when the runtime cannot name the display, e.g.
     * its serial is no longer published), @c serial the display's SR
     * device serial (@ref SrDisplayDescriptor::serial; printable ASCII, no
     * spaces), and @c present 1 when that tracker sees a face. Parse it with
     * e.g. @code sscanf(msg, "display=%llu serial=%31s present=%u", ...) @endcode
     *
     * Raised on every change, within about 100 ms, with no debounce: a face
     * at the edge of the camera's view can toggle it per frame. A callback
     * also receives every display's last state when
     * @ref srSystemMonitorAddCallback adds it, on the calling thread; that
     * replay can overlap a live event for the same display on the delivery
     * thread, so per display keep the event with the latest @c timeUs.
     * A paused tracker (no
     * application using it) reports 0; a display whose tracker stops reports
     * 0 once. Ignore type 20 unless
     * @ref SrDisplayUserPresenceCapabilities::displayUserPresenceEvent is
     * @ref SR_TRUE: an older runtime passes the service's message through
     * without the @c display= field. An SR Service older than this event
     * sends none, in which case only the machine-wide
     * @ref SR_EVENT_TYPE_USER_FOUND / @ref SR_EVENT_TYPE_USER_LOST arrive.
     * On Linux the client runtime raises it itself, from the trackers' stats files
     * (trackers/<serial>.stats under the runtime directory), within about 100 ms; a tracker
     * older than those files publishes none, and only USER_FOUND / USER_LOST arrive.
     */
    SR_EVENT_TYPE_DISPLAY_USER_PRESENCE  = 20,

    /** @internal Force 32-bit enum width. */
    SR_EVENT_TYPE_MAX_ENUM               = 0x7FFFFFFF
} SrEventType;

/* ------------------------------------------------------------------ */
/* Event structure                                                     */
/* ------------------------------------------------------------------ */

/**
 * @struct SrSystemEvent
 * @brief Describes a single system event delivered to a callback.
 *
 * @note The @c message pointer is only valid for the duration of the
 *       callback invocation. If the application needs to retain the
 *       message it must copy the string before the callback returns.
 *
 * This is a plain value type delivered to the callback by value, so it
 * carries no @c sType / @c pNext extension header.
 */
typedef struct SrSystemEvent {
    /**
     * When the event was raised, on the wall clock: **100-ns ticks since
     * the Unix epoch** (1970-01-01 00:00:00 UTC), on every platform.
     *
     * @warning Despite the name this is not microseconds; the name is kept
     *          for source and binary compatibility. Divide by 10, or use
     *          @ref SR_SYSTEM_EVENT_TIME_TO_UNIX_US, for Unix microseconds.
     *          It is not a Windows @c FILETIME either (that epoch is 1601),
     *          and not the SR prediction clock (@ref srGetTimeUs,
     *          @ref SrEyePair::timeUs: microseconds since boot), so never
     *          subtract one from the other. Being wall-clock time it steps
     *          when the system clock is set. A state replayed by
     *          @ref srSystemMonitorAddCallback keeps the time it was raised.
     */
    uint64_t timeUs;

    /**
     * The type of event.
     */
    SrEventType eventType;

    /**
     * Length of the @c message string in bytes, excluding the null
     * terminator. Zero when no message is attached.
     */
    uint32_t messageLength;

    /**
     * A null-terminated UTF-8 string with additional information
     * about the event, or @c NULL if no message is available.
     *
     * @warning This pointer is only valid during the callback
     *          invocation. The SDK may reuse or free the underlying
     *          buffer as soon as the callback returns.
     */
    const char* message;
} SrSystemEvent;

/** Ticks per second of @ref SrSystemEvent::timeUs (100-ns ticks since the Unix epoch). */
#define SR_SYSTEM_EVENT_TICKS_PER_SECOND 10000000ULL

/** @ref SrSystemEvent::timeUs as microseconds since the Unix epoch. */
#define SR_SYSTEM_EVENT_TIME_TO_UNIX_US(timeUs) ((uint64_t)(timeUs) / 10ULL)

/* ------------------------------------------------------------------ */
/* Callback typedef                                                    */
/* ------------------------------------------------------------------ */

/**
 * @typedef PFN_srSystemEventCallback
 * @brief Prototype for system event callback functions.
 *
 * The callback is invoked on an internal SDK thread. Implementations
 * must be thread-safe and should return promptly to avoid blocking
 * event delivery to other subscribers.
 *
 * @param event     Pointer to the event descriptor. Valid only for
 *                  the duration of the call.
 * @param userData  The opaque pointer that was provided when the
 *                  callback was registered.
 */
typedef void (SR_CALL *PFN_srSystemEventCallback)(const SrSystemEvent* event,
                                          void* userData);

/* ------------------------------------------------------------------ */
/* Creation info                                                       */
/* ------------------------------------------------------------------ */

/**
 * @struct SrSystemMonitorCreateInfo
 * @brief Parameters for creating a system-monitor handle.
 *
 * Pass this structure to @ref srCreateSystemMonitor. In C++ the @c sType
 * field defaults to @ref SR_TYPE_SYSTEM_MONITOR_CREATE_INFO via in-class
 * member initialization; in C, use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, for example, 
 * @code SrSystemMonitorCreateInfo ci = SrSystemMonitorCreateInfo(); @endcode
 */
typedef struct SrSystemMonitorCreateInfo {
#ifdef __cplusplus
    /** Structure type tag.  @ref SR_TYPE_SYSTEM_MONITOR_CREATE_INFO. */
    SrStructureType sType = SR_TYPE_SYSTEM_MONITOR_CREATE_INFO;
    /** Pointer to an extension structure, or @c NULL. */
    const void*     pNext = nullptr;
#else
    SrStructureType sType;
    const void*     pNext;
#endif
} SrSystemMonitorCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrSystemMonitorCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrSystemMonitorCreateInfo with @c sType pre-filled.
 *        C-only; C++ uses the in-class member defaults instead.
 */
#define SrSystemMonitorCreateInfo(...)                    \
    (SrSystemMonitorCreateInfo){                          \
        .sType = SR_TYPE_SYSTEM_MONITOR_CREATE_INFO,      \
        .pNext = NULL,                                    \
        __VA_ARGS__                                       \
    }
#endif

/**
 * @struct SrDisplayUserPresenceCapabilities
 * @brief Whether this runtime delivers @ref SR_EVENT_TYPE_DISPLAY_USER_PRESENCE.
 *
 * Chain it on the @c pNext of @ref SrRuntimeCapabilities before calling
 * @ref srGetRuntimeCapabilities; a runtime that predates it leaves
 * @c displayUserPresenceEvent as initialised (@ref SR_FALSE). It reports
 * the runtime: the events also need an SR Service that publishes them.
 */
typedef struct SrDisplayUserPresenceCapabilities {
#ifdef __cplusplus
    SrStructureType sType                    = SR_TYPE_DISPLAY_USER_PRESENCE_CAPABILITIES; /**< @ref SR_TYPE_DISPLAY_USER_PRESENCE_CAPABILITIES. */
    void*           pNext                    = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    SrBool32        displayUserPresenceEvent = SR_FALSE; /**< @ref SR_TRUE if the runtime delivers @ref SR_EVENT_TYPE_DISPLAY_USER_PRESENCE with its @c display= id. */
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        displayUserPresenceEvent;
#endif
} SrDisplayUserPresenceCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrDisplayUserPresenceCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrDisplayUserPresenceCapabilities with @c sType pre-filled.  C-only.
 */
#define SrDisplayUserPresenceCapabilities(...)                             \
    (SrDisplayUserPresenceCapabilities){                                   \
        .sType                    = SR_TYPE_DISPLAY_USER_PRESENCE_CAPABILITIES, \
        .pNext                    = NULL,                                  \
        .displayUserPresenceEvent = SR_FALSE,                              \
        __VA_ARGS__                                                        \
    }
#endif

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a system-monitor handle for receiving system events.
 *
 * @param instance    A valid SR instance handle.
 * @param pCreateInfo Pointer to an @ref SrSystemMonitorCreateInfo
 *                    structure.
 * @param pSense      Pointer that receives the newly created
 *                    @ref SrSystemMonitor handle on success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or
 *         @p pSense is @c NULL, or if @p pCreateInfo->sType is
 *         incorrect.
 * @return @ref SR_ERROR_OUT_OF_MEMORY on allocation failure.
 */
SrResult SR_CALL srCreateSystemMonitor(SrInstance instance,
                                     const SrSystemMonitorCreateInfo* pCreateInfo,
                                     SrSystemMonitor* pSense);

/**
 * @brief Destroy a system-monitor handle and unregister all its
 *        callbacks.
 *
 * Any callbacks that were added via @ref srSystemMonitorAddCallback
 * are automatically removed. Passing @c NULL is safe and returns
 * @ref SR_SUCCESS.
 *
 * @param sense  The system-monitor handle to destroy, or @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p sense is not a valid
 *         handle.
 */
SrResult SR_CALL srDestroySystemMonitor(SrSystemMonitor sense);

/* ------------------------------------------------------------------ */
/* Callback management                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Register a callback to receive system events.
 *
 * Multiple callbacks may be registered on the same system-monitor
 * handle. Each (callback, userData) pair is treated as a unique
 * registration; adding the same pair twice is a no-op that returns
 * @ref SR_SUCCESS.
 *
 * @p callback may run on the calling thread before this returns: it is
 * given each display's last @ref SR_EVENT_TYPE_DISPLAY_USER_PRESENCE
 * (again, when the pair was already registered). Do not call this while
 * holding a lock the callback takes.
 *
 * @param sense     A valid system-monitor handle.
 * @param callback  The function to invoke when a system event occurs.
 * @param userData  An opaque pointer forwarded to @p callback on each
 *                  invocation. May be @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p sense is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p callback is @c NULL.
 * @return @ref SR_ERROR_OUT_OF_MEMORY if the callback could not be
 *         stored.
 *
 * @see srSystemMonitorRemoveCallback
 */
SrResult SR_CALL srSystemMonitorAddCallback(SrSystemMonitor sense,
                                          PFN_srSystemEventCallback callback,
                                          void* userData);

/**
 * @brief Unregister a previously registered system event callback.
 *
 * Removes the registration that matches both @p callback and
 * @p userData. If no matching registration is found the function
 * returns @ref SR_SUCCESS without side effects.
 *
 * After this function returns the callback is guaranteed not to be
 * invoked again for this registration. If the callback is currently
 * executing on another thread at the time of this call, the function
 * blocks until that invocation completes; when called from inside the
 * callback itself the in-progress invocation finishes normally and the
 * callback is simply not invoked again afterwards.
 *
 * @param sense     A valid system-monitor handle.
 * @param callback  The callback function to remove.
 * @param userData  The same opaque pointer that was passed to
 *                  @ref srSystemMonitorAddCallback.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p sense is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p callback is @c NULL.
 *
 * @see srSystemMonitorAddCallback
 */
SrResult SR_CALL srSystemMonitorRemoveCallback(SrSystemMonitor sense,
                                             PFN_srSystemEventCallback callback,
                                             void* userData);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_system */

#endif /* SR_SYSTEM_H */
