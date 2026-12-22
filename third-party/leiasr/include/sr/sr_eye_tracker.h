/**
 * @file sr_eye_tracker.h
 * @brief Eye tracking: creation, prediction, and asynchronous callbacks.
 *
 * An @ref SrEyeTracker provides real-time 3D eye positions for
 * stereoscopic rendering. Positions are expressed in millimeters
 * relative to the center of the SR display panel.
 *
 * The tracker supports two consumption patterns:
 *
 *  -# **Polling**: call @ref srEyeTrackerPredict from the render thread
 *     with an estimated frame-present latency to obtain a predicted
 *     eye pair.
 *  -# **Callback**: register one or more @ref PFN_srEyePairCallback
 *     functions via @ref srEyeTrackerAddCallback. For a tracker created
 *     with @c enablePrediction @ref SR_FALSE the SDK invokes these on its
 *     internal thread once per raw camera sample; with @ref SR_TRUE once
 *     per prediction made on the instance, on the thread that made it
 *     (see @ref SrEyeTrackerCreateInfo).
 *
 * @warning Callbacks fire on an SDK thread or, for a predicting tracker,
 *          on whichever thread made the prediction, which can be the
 *          application's render thread.  Implementations must be
 *          thread-safe and should avoid blocking for extended periods.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_eye_tracker Eye Tracker
 * @ingroup sr_c_api
 * @brief Eye tracking: creation, prediction, and asynchronous callbacks.
 * @{
 */

#ifndef SR_EYE_TRACKER_H
#define SR_EYE_TRACKER_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Structures                                                          */
/* ------------------------------------------------------------------ */

/**
 * @struct SrEyePair
 * @brief A pair of 3D eye positions at a specific point in time.
 *
 * Eye positions are expressed in millimeters in a coordinate system
 * whose origin is the center of the SR display panel. Positive X
 * points right, positive Y points up, and positive Z points towards
 * the viewer.
 *
 * This structure is used both as output from @ref srEyeTrackerPredict
 * and as the payload delivered to @ref PFN_srEyePairCallback. It is a
 * plain value type: the SDK fills it by value, so it carries no
 * @c sType / @c pNext extension header.
 */
typedef struct SrEyePair {
    /** @brief Monotonically increasing frame identifier. */
    uint64_t         frameId;

    /**
     * @brief Capture time of the sample this was predicted from, in
     *        microseconds since system start.
     *
     * The clock is the one @ref srGetTimeUs reads -- @c QueryPerformanceCounter
     * on Windows -- and is the domain @ref srWeaverSetTargetTime expects.  It
     * is @b not the Unix epoch, does not survive a reboot, and is not
     * comparable across machines.
     *
     * Note this is when the eyes were @em observed, not the instant the
     * positions were predicted @em for: it tells you how old the underlying
     * measurement is, which is the useful thing to check before trusting a
     * prediction built on it.
     */
    uint64_t         timeUs;

    /** @brief Absolute position of the left eye in millimeters. */
    SrPoint3d        leftEye;

    /** @brief Absolute position of the right eye in millimeters. */
    SrPoint3d        rightEye;
} SrEyePair;

/**
 * @struct SrEyeTrackerCreateInfo
 * @brief Parameters for creating an eye tracker.
 *
 * Pass a pointer to this structure to @ref srCreateEyeTracker. In C++ the
 * @c sType field defaults to @ref SR_TYPE_EYE_TRACKER_CREATE_INFO via
 * in-class member initialization; in C use the like-named function-style
 * macro to obtain a compound literal with @c sType already set, e.g.
 * @code SrEyeTrackerCreateInfo ci = SrEyeTrackerCreateInfo(.enablePrediction = SR_TRUE); @endcode
 */
typedef struct SrEyeTrackerCreateInfo {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_EYE_TRACKER_CREATE_INFO. */
    SrStructureType  sType            = SR_TYPE_EYE_TRACKER_CREATE_INFO;
    /** @brief Pointer to an extension structure, or @c NULL. */
    const void*      pNext            = nullptr;
    /**
     * @brief Enable temporal prediction.
     *
     * @ref srEyeTrackerPredict extrapolates eye positions into the
     * future (compensating for render-to-display latency) whatever this
     * flag is set to.
     *
     * The flag selects only what the callbacks registered with
     * @ref srEyeTrackerAddCallback receive: with @ref SR_FALSE each raw
     * camera sample exactly once, as it arrives; with @ref SR_TRUE the
     * predicted pair, once per prediction made on the instance (a weaver
     * predicts at least once per frame it renders).
     */
    SrBool32         enablePrediction = SR_FALSE;
#else
    SrStructureType  sType;
    const void*      pNext;
    SrBool32         enablePrediction;
#endif
} SrEyeTrackerCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrEyeTrackerCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrEyeTrackerCreateInfo with @c sType pre-filled and the
 *        remaining fields zero-defaulted. C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrEyeTrackerCreateInfo(...)                       \
    (SrEyeTrackerCreateInfo){                             \
        .sType            = SR_TYPE_EYE_TRACKER_CREATE_INFO, \
        .pNext            = NULL,                         \
        .enablePrediction = SR_FALSE,                     \
        __VA_ARGS__                                       \
    }
#endif

/**
 * @section sr_eye_tracker_binding One eye tracker per SR display
 *
 * An eye tracker created without an @ref SrDisplayBindingInfo (or with
 * display id 0) reports the eyes the active SR display's camera sees, in that
 * display's frame, as it always has; when the active display changes, it
 * follows.
 *
 * Chaining an @ref SrDisplayBindingInfo binds the tracker to that display's
 * own camera for the handle's whole life, the active display's included: it
 * does not follow a later change of active display. The eyes arrive in the
 * @b bound display's frame (millimetres from the centre of that panel), so
 * they need no transform before being used with a weaver bound to the same
 * display. Prediction uses that device's own tracking settings and
 * calibration. What can be bound is what a weaver can bind
 * (@ref sr_display_binding): the active display, or an FPC-verified display
 * whose device is calibrated on this machine.
 *
 * Binding a display other than the active one fails with
 * @ref SR_ERROR_DEVICE_NOT_AVAILABLE when the SR service has no tracker for
 * that device: a service that predates per-device trackers, a Linux service,
 * a device whose FPC is not authenticated, or a device whose tracker is not
 * running (per-device tracking off, camera not paired); the log says which
 * side refused. Binding the active display does not fail for those reasons:
 * the handle then follows the active display, as an unbound one does, and
 * the log says so once per process. An EDID-only display or an uncalibrated one fails
 * with @ref SR_ERROR_DEVICE_NOT_AVAILABLE, an id the enumeration does not
 * report with @ref SR_ERROR_DISPLAY_NOT_FOUND.
 *
 * A weaver bound to a display tracks the same way, for its weaving and for
 * the eyes it reports. Creating it asks the service once for that device's
 * tracker: normally an immediate answer, up to 1 s if the service does not
 * answer; this applies to every bound weaver, the active display's and
 * externally routed ones included. When the service has no tracker for the
 * device, a weaver bound to the active display tracks whichever device is
 * active, as an unbound one does; a weaver bound to another display weaves
 * for a viewer fixed at that display's default viewing position
 * (@ref srDisplayGetDefaultViewingPosition), since the active display's
 * camera sees another face in another frame. @c SR_SIMULATED_VIEWER and an
 * explicit simulated viewer still take precedence; clearing the simulated
 * viewer returns to that position. Each of the two cases is logged once per
 * process (per weaver backend DLL).
 *
 * Query @ref SrEyeTrackerBindingCapabilities through
 * @ref srGetRuntimeCapabilities to tell a runtime that binds trackers per
 * display from one that refuses every binding but the active display's. It
 * reports the runtime: whether the service on this machine tracks a given
 * display is only known when @ref srCreateEyeTracker answers.
 */

/**
 * @struct SrEyeTrackerBindingCapabilities
 * @brief Whether this runtime binds an eye tracker to an SR display other
 *        than the active one.
 *
 * Chain it on the @c pNext of @ref SrRuntimeCapabilities before calling
 * @ref srGetRuntimeCapabilities; a runtime that predates it leaves
 * @c eyeTrackerPerDevice as initialised (@ref SR_FALSE).
 */
typedef struct SrEyeTrackerBindingCapabilities {
#ifdef __cplusplus
    SrStructureType sType               = SR_TYPE_EYE_TRACKER_BINDING_CAPABILITIES; /**< @ref SR_TYPE_EYE_TRACKER_BINDING_CAPABILITIES. */
    void*           pNext               = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    SrBool32        eyeTrackerPerDevice = SR_FALSE; /**< @ref SR_TRUE if @ref SrDisplayBindingInfo on @ref SrEyeTrackerCreateInfo can name a non-active display. */
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        eyeTrackerPerDevice;
#endif
} SrEyeTrackerBindingCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrEyeTrackerBindingCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrEyeTrackerBindingCapabilities with @c sType pre-filled.  C-only.
 */
#define SrEyeTrackerBindingCapabilities(...)                          \
    (SrEyeTrackerBindingCapabilities){                                \
        .sType               = SR_TYPE_EYE_TRACKER_BINDING_CAPABILITIES, \
        .pNext               = NULL,                                  \
        .eyeTrackerPerDevice = SR_FALSE,                              \
        __VA_ARGS__                                                   \
    }
#endif

/* ------------------------------------------------------------------ */
/* Callback type                                                       */
/* ------------------------------------------------------------------ */

/**
 * @typedef PFN_srEyePairCallback
 * @brief Prototype for asynchronous eye-pair notification callbacks.
 *
 * The SDK invokes this function each time a new eye pair is available:
 * a raw camera sample, on its internal thread, for a tracker created
 * with @c enablePrediction @ref SR_FALSE; a prediction, on the thread
 * that made it, for one created with @ref SR_TRUE (see
 * @ref SrEyeTrackerCreateInfo).
 *
 * @param[in] eyePair   Pointer to the new eye-pair data. Valid only
 *                      for the duration of the callback invocation;
 *                      the callee must copy the data if it needs to
 *                      retain it.
 * @param[in] userData  The opaque pointer that was supplied when the
 *                      callback was registered via
 *                      @ref srEyeTrackerAddCallback.
 *
 * @warning This function is called on an SDK thread or on the thread
 *          that made the prediction.
 *          Implementations must be thread-safe. Avoid long-running
 *          operations (disk I/O, heavy computation) as they will stall
 *          the tracking pipeline.
 */
typedef void (SR_CALL *PFN_srEyePairCallback)(const SrEyePair* eyePair,
                                      void*            userData);

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create an eye tracker associated with an SR instance.
 *
 * @param[in]  instance     A valid, initialised @ref SrInstance.
 * @param[in]  pCreateInfo  Pointer to a valid
 *                          @ref SrEyeTrackerCreateInfo. Must not be
 *                          @c NULL.
 * @param[out] pEyeTracker  On success, receives the new eye-tracker
 *                          handle. Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any required parameter is
 *         @c NULL or invalid.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_DEVICE_NOT_AVAILABLE if no tracking device is
 *         present, or an @ref SrDisplayBindingInfo names a display the
 *         service does not track (see @ref sr_eye_tracker_binding).
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if an @ref SrDisplayBindingInfo
 *         names an id @ref srEnumerateDisplays does not report.
 * @return @ref SR_ERROR_OUT_OF_MEMORY if allocation fails.
 *
 * @note The eye tracker must be created and any callbacks registered
 *       before @ref srInitialize is called on the owning instance.
 *
 * @see srDestroyEyeTracker
 */
SrResult SR_CALL srCreateEyeTracker(SrInstance                      instance,
                                    const SrEyeTrackerCreateInfo*   pCreateInfo,
                                    SrEyeTracker*                   pEyeTracker);

/**
 * @brief Destroy an eye tracker and release its resources.
 *
 * All registered callbacks are implicitly removed. After this call
 * the @p eyeTracker handle is invalid and must not be used again.
 *
 * @param[in] eyeTracker  The eye tracker to destroy. May be @c NULL,
 *                        in which case the call is a no-op.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p eyeTracker is not a valid
 *         handle.
 *
 * @see srCreateEyeTracker
 */
SrResult SR_CALL srDestroyEyeTracker(SrEyeTracker eyeTracker);

/**
 * @brief Predict eye positions for a future point in time.
 *
 * Uses the tracker's prediction model to extrapolate the current eye
 * positions forward by @p latencyUs microseconds. This compensates
 * for the total render-to-display latency and reduces perceived
 * tracking lag.
 *
 * It extrapolates whatever @c enablePrediction was set to; that flag
 * selects only what the callbacks receive.
 *
 * @param[in]  eyeTracker  A valid eye-tracker handle.
 * @param[in]  latencyUs   Predicted latency in microseconds from the
 *                         current time to frame presentation.  Must
 *                         be >= 0.
 * @param[out] pEyePair    Receives the predicted left and right eye
 *                         positions. Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p eyeTracker is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pEyePair is @c NULL.
 * @return @ref SR_ERROR_DEVICE_NOT_AVAILABLE if no tracking data is
 *         available yet.
 * @return @ref SR_ERROR_PLATFORM_DISCONNECTED while the connection to
 *         the SR Service is down (for example, when the service is restarting): a
 *         prediction from the last samples received is not a current
 *         one. Nothing is written to @p pEyePair. The runtime
 *         reconnects and re-subscribes on its own; call again later.
 *
 * @note This function is safe to call from any thread, including the
 *       application's render thread.
 */
SrResult SR_CALL srEyeTrackerPredict(SrEyeTracker eyeTracker,
                                     uint64_t     latencyUs,
                                     SrEyePair*   pEyePair);

/**
 * @brief Register a callback for asynchronous eye-pair notifications.
 *
 * The callback is invoked each time a new eye pair is available: once
 * per raw camera sample, on the SDK's internal thread, when the tracker
 * was created with @c enablePrediction @ref SR_FALSE; once per
 * prediction, on the thread that made it, with @ref SR_TRUE.
 * Multiple callbacks may be registered on the same tracker. Each
 * (callback, userData) pair is a unique registration; adding the same
 * pair twice is a no-op that returns @ref SR_SUCCESS.
 *
 * @param[in] eyeTracker  A valid eye-tracker handle.
 * @param[in] callback    Function pointer to invoke.  Must not be
 *                        @c NULL.
 * @param[in] userData    Opaque pointer passed through to @p callback
 *                        on each invocation.  May be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p eyeTracker is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p callback is @c NULL.
 *
 * @note Callbacks must be registered before @ref srInitialize is
 *       called on the owning instance.
 *
 * @see srEyeTrackerRemoveCallback
 */
SrResult SR_CALL srEyeTrackerAddCallback(SrEyeTracker         eyeTracker,
                                         PFN_srEyePairCallback callback,
                                         void*                 userData);

/**
 * @brief Remove a previously registered eye-pair callback.
 *
 * The callback is identified by both the function pointer and the
 * @p userData value that were supplied to @ref srEyeTrackerAddCallback.
 * If the specified (callback, userData) pair is not found the function
 * returns @ref SR_SUCCESS without side effects.
 *
 * After this function returns the callback is guaranteed not to be
 * invoked again for this registration. If the callback is currently
 * executing on another thread the function blocks until that invocation
 * completes; when called from inside the callback itself the in-progress
 * invocation finishes normally and the callback is simply not invoked
 * again afterwards.
 *
 * @param[in] eyeTracker  A valid eye-tracker handle.
 * @param[in] callback    The function pointer to remove.  Must not be
 *                        @c NULL.
 * @param[in] userData    The user-data pointer that was passed when the
 *                        callback was registered.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p eyeTracker is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p callback is @c NULL.
 *
 * @see srEyeTrackerAddCallback
 */
SrResult SR_CALL srEyeTrackerRemoveCallback(SrEyeTracker         eyeTracker,
                                            PFN_srEyePairCallback callback,
                                            void*                 userData);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_eye_tracker */

#endif /* SR_EYE_TRACKER_H */
