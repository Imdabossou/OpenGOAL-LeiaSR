/**
 * @file sr_gesture.h
 * @brief Gesture recognition from hand-pose data.
 *
 * An @ref SrGestureRecognizer classifies an @ref SrHandPose into a
 * discrete gesture (fist, flat, pinch, etc.) using a neural-network
 * model. The recognizer is created with a specific @ref SrGestureModel
 * and can then be queried synchronously via
 * @ref srGestureRecognizerPredict.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_gesture Gestures
 * @ingroup sr_c_api
 * @brief Gesture recognition from hand-pose data.
 * @{
 */

#ifndef SR_GESTURE_H
#define SR_GESTURE_H

#include "sr_types.h"
#include "sr_hand_tracker.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Enumerations                                                        */
/* ------------------------------------------------------------------ */

/**
 * @enum SrGestureModel
 * @brief Identifies the neural-network model used for gesture recognition.
 */
typedef enum SrGestureModel {
    /** Fourth-generation neural-network gesture model. */
    SR_GESTURE_MODEL_NN4      = 0,

    /** Fifth-generation neural-network gesture model (recommended). */
    SR_GESTURE_MODEL_NN5      = 1,

    /** @internal Force 32-bit enum width. */
    SR_GESTURE_MODEL_MAX_ENUM = 0x7FFFFFFF
} SrGestureModel;

/**
 * @enum SrGestureName
 * @brief Recognised gesture classifications.
 */
typedef enum SrGestureName {
    /** Closed fist. */
    SR_GESTURE_FIST               = 0,

    /** Open flat hand. */
    SR_GESTURE_FLAT               = 1,

    /** Thumb-and-index pinch. */
    SR_GESTURE_PINCH              = 2,

    /** Pinch-grab-release sequence (transient gesture). */
    SR_GESTURE_PINCH_GRAB_RELEASE = 3,

    /** Index finger pointing. */
    SR_GESTURE_POINT              = 4,

    /** @internal Force 32-bit enum width. */
    SR_GESTURE_MAX_ENUM           = 0x7FFFFFFF
} SrGestureName;

/* ------------------------------------------------------------------ */
/* Structures                                                          */
/* ------------------------------------------------------------------ */

/**
 * @struct SrGestureData
 * @brief Output of a gesture classification prediction.
 *
 * Populated by @ref srGestureRecognizerPredict with the recognised
 * gesture name derived from an input @ref SrHandPose. It is a plain
 * value type filled by the SDK, so it carries no @c sType / @c pNext
 * extension header.
 */
typedef struct SrGestureData {
    /** @brief The recognised gesture. */
    SrGestureName    gestureName;
} SrGestureData;

/**
 * @struct SrGestureRecognizerCreateInfo
 * @brief Parameters for creating a gesture recognizer.
 *
 * Pass a pointer to this structure to @ref srCreateGestureRecognizer.
 * In C++ the @c sType field defaults to
 * @ref SR_TYPE_GESTURE_RECOGNIZER_CREATE_INFO via in-class member
 * initialization; in C use the like-named function-style macro to obtain
 * a compound literal with @c sType already set, for example, 
 * @code SrGestureRecognizerCreateInfo ci = SrGestureRecognizerCreateInfo(); @endcode
 */
typedef struct SrGestureRecognizerCreateInfo {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_GESTURE_RECOGNIZER_CREATE_INFO. */
    SrStructureType  sType = SR_TYPE_GESTURE_RECOGNIZER_CREATE_INFO;
    /** @brief Pointer to an extension structure, or @c NULL. */
    const void*      pNext = nullptr;
    /**
     * @brief The neural-network model to use for classification.
     *
     * See @ref SrGestureModel for available models.
     */
    SrGestureModel   model = SR_GESTURE_MODEL_NN5;
#else
    SrStructureType  sType;
    const void*      pNext;
    SrGestureModel   model;
#endif
} SrGestureRecognizerCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrGestureRecognizerCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrGestureRecognizerCreateInfo with @c sType pre-filled and
 *        the remaining fields defaulted. C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrGestureRecognizerCreateInfo(...)                       \
    (SrGestureRecognizerCreateInfo){                             \
        .sType = SR_TYPE_GESTURE_RECOGNIZER_CREATE_INFO,         \
        .pNext = NULL,                                           \
        .model = SR_GESTURE_MODEL_NN5,                           \
        __VA_ARGS__                                              \
    }
#endif

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a gesture recognizer associated with an SR instance.
 *
 * The recognizer loads the specified neural-network model and is ready
 * to classify hand poses via @ref srGestureRecognizerPredict once the
 * instance has been initialised.
 *
 * @param[in]  instance     A valid, initialised @ref SrInstance.
 * @param[in]  pCreateInfo  Pointer to a valid
 *                          @ref SrGestureRecognizerCreateInfo. Must
 *                          not be @c NULL.
 * @param[out] pRecognizer  On success, receives the new recognizer
 *                          handle. Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any required parameter is
 *         @c NULL or invalid.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the requested
 *         @ref SrGestureModel is not available on this device.
 * @return @ref SR_ERROR_OUT_OF_MEMORY if allocation fails.
 *
 * @see srDestroyGestureRecognizer
 */
SrResult SR_CALL srCreateGestureRecognizer(
    SrInstance                              instance,
    const SrGestureRecognizerCreateInfo*    pCreateInfo,
    SrGestureRecognizer*                    pRecognizer);

/**
 * @brief Destroy a gesture recognizer and release its resources.
 *
 * After this call the @p recognizer handle is invalid and must not be
 * used again.
 *
 * @param[in] recognizer  The recognizer to destroy.  May be @c NULL,
 *                        in which case the call is a no-op.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p recognizer is not a valid
 *         handle.
 *
 * @see srCreateGestureRecognizer
 */
SrResult SR_CALL srDestroyGestureRecognizer(SrGestureRecognizer recognizer);

/**
 * @brief Classify a hand pose into a gesture.
 *
 * Runs the neural-network model on the provided @ref SrHandPose and
 * writes the classification result into @p pGestureData.
 *
 * @param[in]  recognizer    A valid gesture-recognizer handle.
 * @param[in]  pHandPose     Pointer to the hand pose to classify.
 *                           Must not be @c NULL.
 * @param[out] pGestureData  Receives the classification result.
 *                           Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p recognizer is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pHandPose or
 *         @p pGestureData is @c NULL.
 *
 * @note This function is safe to call from any thread. The recognizer
 *       is internally synchronised and may be shared across threads.
 */
SrResult SR_CALL srGestureRecognizerPredict(
    SrGestureRecognizer  recognizer,
    const SrHandPose*    pHandPose,
    SrGestureData*       pGestureData);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_gesture */

#endif /* SR_GESTURE_H */
