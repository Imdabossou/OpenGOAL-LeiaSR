/**
 * @file sr_hand_tracker.h
 * @brief Hand tracking: creation, callback registration, and hand pose data.
 *
 * An @ref SrHandTracker provides real-time 3D hand-joint positions.
 * Each tracked hand is represented by an @ref SrHandPose structure
 * containing @ref SR_HAND_JOINT_COUNT (21) joint positions in
 * millimeters relative to the centre of the SR display panel.
 *
 * Hand data is delivered asynchronously through registered
 * @ref PFN_srHandPoseCallback functions, which are invoked on the
 * SDK's internal worker thread.
 *
 * @warning Callbacks fire on the SDK's internal thread. Implementations
 *          must be thread-safe and should avoid blocking for extended
 *          periods.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_hand_tracker Hand Tracker
 * @ingroup sr_c_api
 * @brief Hand tracking: creation, callback registration, and hand pose data.
 * @{
 */

#ifndef SR_HAND_TRACKER_H
#define SR_HAND_TRACKER_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */

/**
 * @def SR_HAND_JOINT_COUNT
 * @brief Number of joints in a tracked hand skeleton.
 *
 * The 21 joints follow the standard hand-skeleton layout:
 * wrist, thumb (4 joints), index (4), middle (4), ring (4), pinky (4).
 */
#define SR_HAND_JOINT_COUNT 21

/* ------------------------------------------------------------------ */
/* Enumerations                                                        */
/* ------------------------------------------------------------------ */

/**
 * @enum SrHandSide
 * @brief Identifies which hand (left or right) a pose belongs to.
 */
typedef enum SrHandSide {
    /** Left hand. */
    SR_HAND_SIDE_LEFT     = 0,

    /** Right hand. */
    SR_HAND_SIDE_RIGHT    = 1,

    /** @internal Force 32-bit enum width. */
    SR_HAND_SIDE_MAX_ENUM = 0x7FFFFFFF
} SrHandSide;

/* ------------------------------------------------------------------ */
/* Structures                                                          */
/* ------------------------------------------------------------------ */

/**
 * @struct SrHandPose
 * @brief A snapshot of one tracked hand at a specific point in time.
 *
 * Joint positions are expressed in millimeters in the same coordinate
 * system as @ref SrEyePair: origin at display centre, +X right, +Y up,
 * +Z towards the viewer. It is a plain value type delivered to the
 * callback by value, so it carries no @c sType / @c pNext extension
 * header.
 */
typedef struct SrHandPose {
    /** @brief Monotonically increasing frame identifier. */
    uint64_t         frameId;

    /** @brief Timestamp in microseconds since an unspecified epoch. */
    uint64_t         timeUs;

    /**
     * @brief Unique identifier for this tracked hand.
     *
     * Stable across frames as long as the hand remains in view.
     * A value of 0 indicates the hand ID is unknown.
     */
    uint64_t         handId;

    /** @brief Which hand this pose represents. */
    SrHandSide       side;

    /**
     * @brief 3D positions of the 21 hand joints, in millimeters.
     *
     * Joint ordering: wrist, thumb (CMC, MCP, IP, tip),
     * index (MCP, PIP, DIP, tip), middle (MCP, PIP, DIP, tip),
     * ring (MCP, PIP, DIP, tip), pinky (MCP, PIP, DIP, tip).
     */
    SrPoint3d        joints[SR_HAND_JOINT_COUNT];

    /**
     * @brief Convenience: estimated palm centre position in millimeters.
     *
     * Derived from the joint data; provided for quick access without
     * the caller having to compute it manually.
     */
    SrPoint3d        palm;
} SrHandPose;

/**
 * @struct SrHandTrackerCreateInfo
 * @brief Parameters for creating a hand tracker.
 *
 * Pass a pointer to this structure to @ref srCreateHandTracker. In C++ the
 * @c sType field defaults to @ref SR_TYPE_HAND_TRACKER_CREATE_INFO via
 * in-class member initialization; in C use the like-named function-style
 * macro to obtain a compound literal with @c sType already set, for example, 
 * @code SrHandTrackerCreateInfo ci = SrHandTrackerCreateInfo(); @endcode
 */
typedef struct SrHandTrackerCreateInfo {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_HAND_TRACKER_CREATE_INFO. */
    SrStructureType  sType = SR_TYPE_HAND_TRACKER_CREATE_INFO;
    /** @brief Pointer to an extension structure, or @c NULL. */
    const void*      pNext = nullptr;
#else
    SrStructureType  sType;
    const void*      pNext;
#endif
} SrHandTrackerCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrHandTrackerCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrHandTrackerCreateInfo with @c sType pre-filled. C-only;
 *        C++ uses the in-class member defaults instead.
 */
#define SrHandTrackerCreateInfo(...)                      \
    (SrHandTrackerCreateInfo){                            \
        .sType = SR_TYPE_HAND_TRACKER_CREATE_INFO,        \
        .pNext = NULL,                                    \
        __VA_ARGS__                                       \
    }
#endif

/* ------------------------------------------------------------------ */
/* Callback type                                                       */
/* ------------------------------------------------------------------ */

/**
 * @typedef PFN_srHandPoseCallback
 * @brief Prototype for asynchronous hand-pose notification callbacks.
 *
 * The SDK invokes this function on its internal worker thread each
 * time a new hand-pose sample is available. A separate invocation
 * occurs for each tracked hand.
 *
 * @param[in] handPose  Pointer to the new hand-pose data. Valid only
 *                      for the duration of the callback invocation;
 *                      the callee must copy the data if it needs to
 *                      retain it.
 * @param[in] userData  The opaque pointer that was supplied when the
 *                      callback was registered via
 *                      @ref srHandTrackerAddCallback.
 *
 * @warning This function is called on the SDK's internal thread.
 *          Implementations must be thread-safe.  Avoid long-running
 *          operations (disk I/O, heavy computation) as they will stall
 *          the tracking pipeline.
 */
typedef void (SR_CALL *PFN_srHandPoseCallback)(const SrHandPose* handPose,
                                       void*             userData);

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a hand tracker associated with an SR instance.
 *
 * @param[in]  instance      A valid, initialised @ref SrInstance.
 * @param[in]  pCreateInfo   Pointer to a valid
 *                           @ref SrHandTrackerCreateInfo. Must not be
 *                           @c NULL.
 * @param[out] pHandTracker  On success, receives the new hand-tracker
 *                           handle. Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any required parameter is
 *         @c NULL or invalid.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_DEVICE_NOT_AVAILABLE if no hand-tracking device
 *         is present.
 * @return @ref SR_ERROR_OUT_OF_MEMORY if allocation fails.
 *
 * @note The hand tracker must be created and any callbacks registered
 *       before @ref srInitialize is called on the owning instance.
 *
 * @see srDestroyHandTracker
 */
SrResult SR_CALL srCreateHandTracker(SrInstance                       instance,
                                     const SrHandTrackerCreateInfo*   pCreateInfo,
                                     SrHandTracker*                   pHandTracker);

/**
 * @brief Destroy a hand tracker and release its resources.
 *
 * All registered callbacks are implicitly removed. After this call
 * the @p handTracker handle is invalid and must not be used again.
 *
 * @param[in] handTracker  The hand tracker to destroy.  May be @c NULL,
 *                         in which case the call is a no-op.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p handTracker is not a valid
 *         handle.
 *
 * @see srCreateHandTracker
 */
SrResult SR_CALL srDestroyHandTracker(SrHandTracker handTracker);

/**
 * @brief Register a callback for asynchronous hand-pose notifications.
 *
 * The callback is invoked on the SDK's internal worker thread each
 * time a new hand-pose sample arrives. Multiple callbacks may be
 * registered on the same tracker. Each (callback, userData) pair is a
 * unique registration; adding the same pair twice is a no-op that
 * returns @ref SR_SUCCESS.
 *
 * @param[in] handTracker  A valid hand-tracker handle.
 * @param[in] callback     Function pointer to invoke. Must not be
 *                         @c NULL.
 * @param[in] userData     Opaque pointer passed through to @p callback
 *                         on each invocation.  May be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p handTracker is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p callback is @c NULL.
 *
 * @note Callbacks must be registered before @ref srInitialize is
 *       called on the owning instance.
 *
 * @see srHandTrackerRemoveCallback
 */
SrResult SR_CALL srHandTrackerAddCallback(SrHandTracker          handTracker,
                                          PFN_srHandPoseCallback callback,
                                          void*                  userData);

/**
 * @brief Remove a previously registered hand-pose callback.
 *
 * The callback is identified by both the function pointer and the
 * @p userData value that were supplied to @ref srHandTrackerAddCallback.
 * If the specified (callback, userData) pair is not found the function
 * returns @ref SR_SUCCESS without side effects.
 *
 * After this function returns, the callback is guaranteed not to be
 * invoked again for this registration. If the callback is currently
 * executing on another thread, the function blocks until that invocation
 * completes; when called from inside the callback itself the in-progress
 * invocation finishes normally and the callback is simply not invoked
 * again afterwards.
 *
 * @param[in] handTracker  A valid hand-tracker handle.
 * @param[in] callback     The function pointer to remove. Must not be
 *                         @c NULL.
 * @param[in] userData     The user-data pointer that was passed when the
 *                         callback was registered.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p handTracker is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p callback is @c NULL.
 *
 * @see srHandTrackerAddCallback
 */
SrResult SR_CALL srHandTrackerRemoveCallback(SrHandTracker          handTracker,
                                             PFN_srHandPoseCallback callback,
                                             void*                  userData);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_hand_tracker */

#endif /* SR_HAND_TRACKER_H */
