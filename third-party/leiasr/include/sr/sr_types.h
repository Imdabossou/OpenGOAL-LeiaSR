/**
 * @file sr_types.h
 * @brief Fundamental types, opaque handles, and extensible structure base.
 *
 * This header defines the core scalar types, geometric primitives, opaque
 * handle typedefs, structure-type enumeration, and the extensible base
 * structures used throughout the Leia SDK API.
 *
 * Every public structure begins with an @ref SrStructureType tag and an
 * optional @c pNext pointer, enabling future extensions without breaking
 * ABI compatibility (following the Vulkan extensible-struct pattern).
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_types Types
 * @ingroup sr_c_api
 * @brief Fundamental types, opaque handles, and extensible structure base.
 * @{
 */

#ifndef SR_TYPES_H
#define SR_TYPES_H
#include <stdint.h>

#include "sr_platform.h"
#include "sr_result.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Boolean type                                                        */
/* ------------------------------------------------------------------ */

/**
 * @typedef SrBool32
 * @brief 32-bit boolean type for stable ABI width.
 *
 * Use @ref SR_TRUE and @ref SR_FALSE rather than bare integer literals.
 */
typedef uint32_t SrBool32;

/** @brief Boolean true value. */
#define SR_TRUE  1u

/** @brief Boolean false value. */
#define SR_FALSE 0u

/* ------------------------------------------------------------------ */
/* Flag type                                                           */
/* ------------------------------------------------------------------ */

/**
 * @typedef SrFlags64
 * @brief 64-bit flags type reserved for future bitmask fields.
 */
typedef uint64_t SrFlags64;

/* ------------------------------------------------------------------ */
/* Geometric primitives                                                */
/* ------------------------------------------------------------------ */

/**
 * @struct SrPoint3d
 * @brief A 3-component point/vector with double-precision components.
 */
typedef struct SrPoint3d {
    double x; /**< X component. */
    double y; /**< Y component. */
    double z; /**< Z component. */
} SrPoint3d;

/**
 * @struct SrPoint3f
 * @brief A 3-component point/vector with single-precision components.
 */
typedef struct SrPoint3f {
    float x; /**< X component. */
    float y; /**< Y component. */
    float z; /**< Z component. */
} SrPoint3f;

/**
 * @struct SrPoint2f
 * @brief A 2-component point/vector with single-precision components.
 */
typedef struct SrPoint2f {
    float x; /**< X component. */
    float y; /**< Y component. */
} SrPoint2f;

/**
 * @struct SrRecti
 * @brief An axis-aligned rectangle with 64-bit integer edges.
 *
 * The rectangle is defined by its four edges in screen coordinates.
 * The convention is left <= right and top <= bottom.
 */
typedef struct SrRecti {
    int64_t left;   /**< Left edge (inclusive). */
    int64_t top;    /**< Top edge (inclusive). */
    int64_t right;  /**< Right edge (exclusive). */
    int64_t bottom; /**< Bottom edge (exclusive). */
} SrRecti;

/* ------------------------------------------------------------------ */
/* Opaque handles                                                      */
/* ------------------------------------------------------------------ */

/** @} */ /* sr_c_types: the page below is a top-level page, not part of the group */

/**
 * @page sr_handle_lifetime Handle lifetime and validity
 *
 * Every @c Sr* handle below is an opaque pointer to a runtime-owned
 * object. The SDK does not validate handles or track their liveness, so
 * the following rules are the caller's responsibility:
 *
 *  - <b>Creation/destruction.</b> Each handle is produced by its
 *    @c srCreate* call and released by the matching @c srDestroy* call.
 *  - <b>Destroying @c NULL</b> is always a safe no-op and returns
 *    @ref SR_SUCCESS.
 *  - <b>Use-after-destroy is undefined behaviour.</b> Once a handle has
 *    been destroyed it is invalid; passing it to any function --
 *    including a second @c srDestroy* (double-destroy) -- is undefined
 *    behaviour, not a detectable error. The SDK carries no magic tag or
 *    generation counter, so a stale handle cannot be recognised.
 *  - <b>Addresses may be recycled.</b> A later @c srCreate* may return
 *    the same pointer value a destroyed handle had. Comparing a stale
 *    handle against a live one is therefore meaningless.
 *
 * In short: handles follow the Vulkan/OpenXR model -- treat a destroyed
 * handle as poison, null it out at the call site, and never reuse or
 * re-destroy it.
 */

/** @addtogroup sr_c_types
 * @{
 */

/**
 * @typedef SrInstance
 * @brief Opaque handle to the Leia SDK runtime instance.
 *
 * Created with @c srCreateInstance, destroyed with @c srDestroyInstance.
 * Exactly one instance should exist per process.
 */
typedef struct SrInstance_T* SrInstance;

/**
 * @typedef SrDisplay
 * @brief Opaque handle to a stereoscopic display.
 *
 * Obtained through @c srCreateDisplay after enumerating available
 * displays via the instance.
 */
typedef struct SrDisplay_T* SrDisplay;

/**
 * @typedef SrEyeTracker
 * @brief Opaque handle to an eye-tracking subsystem.
 *
 * Created with @c srCreateEyeTracker; provides per-frame eye positions.
 */
typedef struct SrEyeTracker_T* SrEyeTracker;

/**
 * @typedef SrHandTracker
 * @brief Opaque handle to a hand-tracking subsystem.
 *
 * Created with @c srCreateHandTracker; provides per-frame hand poses.
 */
typedef struct SrHandTracker_T* SrHandTracker;

/**
 * @typedef SrGestureRecognizer
 * @brief Opaque handle to a gesture recognition subsystem.
 *
 * Created with @c srCreateGestureRecognizer; classifies hand gestures.
 */
typedef struct SrGestureRecognizer_T* SrGestureRecognizer;

/**
 * @typedef SrWeaver
 * @brief Opaque handle to the interlacing/weaving engine.
 *
 * Created with a graphics-API-specific create-info structure. The weaver
 * converts stereo views into the display-native interlaced format.
 */
typedef struct SrWeaver_T* SrWeaver;

/**
 * @typedef SrLens
 * @brief Opaque handle to the lens (light-field) hardware control.
 *
 * Created with @c srCreateLens; controls the switchable backlight state.
 */
typedef struct SrLens_T* SrLens;

/**
 * @typedef SrSystemMonitor
 * @brief Opaque handle to the system event/sensor aggregator.
 *
 * Created with @c srCreateSystemMonitor; provides system-level events
 * such as display connect / disconnect and user presence changes.
 */
typedef struct SrSystemMonitor_T* SrSystemMonitor;

/* ------------------------------------------------------------------ */
/* Structure type enumeration                                          */
/* ------------------------------------------------------------------ */

/**
 * @enum SrStructureType
 * @brief Identifies the concrete type of an extensible structure.
 *
 * Every extensible structure begins with a @c sType field set to the
 * matching enumerant, enabling generic traversal of @c pNext chains.
 */
typedef enum SrStructureType {
    /** @c SrInstanceCreateInfo */
    SR_TYPE_INSTANCE_CREATE_INFO              =  1,
    /** @c SrDisplayCreateInfo */
    SR_TYPE_DISPLAY_CREATE_INFO               =  2,
    /** @c SrDisplayInfo */
    SR_TYPE_DISPLAY_INFO                      =  3,
    /** @c SrEyeTrackerCreateInfo */
    SR_TYPE_EYE_TRACKER_CREATE_INFO           =  4,
    /** @c SrWeaverCreateInfoDX11 */
    SR_TYPE_WEAVER_CREATE_INFO_DX11           =  6,
    /** @c SrWeaverCreateInfoDX12 */
    SR_TYPE_WEAVER_CREATE_INFO_DX12           =  7,
    /** @c SrWeaverCreateInfoGL */
    SR_TYPE_WEAVER_CREATE_INFO_GL             =  8,
    /** @c SrWeaverCreateInfoVulkan */
    SR_TYPE_WEAVER_CREATE_INFO_VULKAN         =  9,
    /** @c SrLensCreateInfo */
    SR_TYPE_LENS_CREATE_INFO                  = 10,
    /** @c SrSystemMonitorCreateInfo */
    SR_TYPE_SYSTEM_MONITOR_CREATE_INFO        = 11,
    /** @c SrMonitorInfo */
    SR_TYPE_MONITOR_INFO                      = 13,
    /** @c SrHandTrackerCreateInfo */
    SR_TYPE_HAND_TRACKER_CREATE_INFO          = 14,
    /** @c SrGestureRecognizerCreateInfo */
    SR_TYPE_GESTURE_RECOGNIZER_CREATE_INFO    = 16,
    /** @c SrRuntimeCapabilities */
    SR_TYPE_RUNTIME_CAPABILITIES              = 18,
    /** @c SrEffectiveViews */
    SR_TYPE_EFFECTIVE_VIEWS                   = 19,
    /** @c SrWeaverCreateInfoMetal (macOS bring-up line; 20 was reserved for it, ST-5801). */
    SR_TYPE_WEAVER_CREATE_INFO_METAL          = 20,
    /** @c SrSimulatedViewer */
    SR_TYPE_SIMULATED_VIEWER                  = 21,
    /** @c SrWeaverRoutingInfo (chained on a weaver create-info). */
    SR_TYPE_WEAVER_ROUTING_INFO               = 22,
    /** @c SrDisplayBindingInfo (chained on a display, weaver, lens or eye-tracker create-info). */
    SR_TYPE_DISPLAY_BINDING_INFO              = 23,
    /** @c SrWeaverRoutingCapabilities (chained on @c SrRuntimeCapabilities). */
    SR_TYPE_WEAVER_ROUTING_CAPABILITIES       = 24,
    /** @c SrDisplayDescriptor (filled by @c srEnumerateDisplays). */
    SR_TYPE_DISPLAY_DESCRIPTOR                = 25,
    /** @c SrDisplayBindingCapabilities (chained on @c SrRuntimeCapabilities). */
    SR_TYPE_DISPLAY_BINDING_CAPABILITIES      = 26,
    /** @c SrLensBindingCapabilities (chained on @c SrRuntimeCapabilities). */
    SR_TYPE_LENS_BINDING_CAPABILITIES         = 27,
    /** @c SrEyeTrackerBindingCapabilities (chained on @c SrRuntimeCapabilities). */
    SR_TYPE_EYE_TRACKER_BINDING_CAPABILITIES  = 28,
    /** @c SrWeaverWaylandSurfaceInfo (chained on an OpenGL or Vulkan weaver create-info, Linux). */
    SR_TYPE_WEAVER_WAYLAND_SURFACE_INFO       = 29,
    /** @c SrWeaverMotionCapabilities (chained on @c SrRuntimeCapabilities). */
    SR_TYPE_WEAVER_MOTION_CAPABILITIES        = 30,
    /* Allocation of the values from 27 on:
     * 27 = SR_TYPE_LENS_BINDING_CAPABILITIES;
     * 28 = SR_TYPE_EYE_TRACKER_BINDING_CAPABILITIES;
     * 29 = SR_TYPE_WEAVER_WAYLAND_SURFACE_INFO and 30 = SR_TYPE_WEAVER_MOTION_CAPABILITIES
     * (Linux window motion); 31 = SR_TYPE_MONITOR_DESCRIPTOR (srEnumerateMonitors);
     * 32 = SR_TYPE_DISPLAY_USER_PRESENCE_CAPABILITIES; 33-36 are reserved for a future
     * multi-viewer extension, which is not available in this release: no structure of
     * this SDK uses them, and the runtime skips them in a pNext chain;
     * 37 = SR_TYPE_ENTITLEMENT_UNWRAP_INFO (srUnwrapEntitlementKey). The next free value
     * is 38. */
    /** @c SrMonitorDescriptor (filled by @c srEnumerateMonitors). */
    SR_TYPE_MONITOR_DESCRIPTOR                = 31,
    /** @c SrDisplayUserPresenceCapabilities (sr_system.h; chained on @c SrRuntimeCapabilities). */
    SR_TYPE_DISPLAY_USER_PRESENCE_CAPABILITIES = 32,
    /** Reserved for a future multi-viewer extension; not available in this release. */
    SR_TYPE_VIEWER_TRACKER_CREATE_INFO        = 33,
    /** Reserved for a future multi-viewer extension; not available in this release. */
    SR_TYPE_VIEWER_SET                        = 34,
    /** Reserved for a future multi-viewer extension; not available in this release. */
    SR_TYPE_MULTI_VIEWER_CAPABILITIES         = 35,
    /** Reserved for a future multi-viewer extension; not available in this release. */
    SR_TYPE_MULTI_VIEWER_CONFIG               = 36,
    /** @c SrEntitlementUnwrapInfo (sr_entitlement.h, @c srUnwrapEntitlementKey). */
    SR_TYPE_ENTITLEMENT_UNWRAP_INFO           = 37,

    /**
     * @brief Force the enum to 32-bit width.
     * @internal Not a valid structure type.
     */
    SR_TYPE_MAX_ENUM                          = 0x7FFFFFFF
} SrStructureType;

/* ------------------------------------------------------------------ */
/* Extensible structure base types                                     */
/* ------------------------------------------------------------------ */

/**
 * @struct SrBaseInStructure
 * @brief Base for read-only extensible structures (input to the API).
 *
 * All "create-info" and similar input structures begin with the same
 * two fields, so the runtime can walk the @c pNext chain generically.
 *
 * @code
 * typedef struct SrFooCreateInfo {
 *     SrStructureType                 sType;
 *     const struct SrBaseInStructure* pNext;
 *     ...
 * } SrFooCreateInfo;
 * @endcode
 */
typedef struct SrBaseInStructure {
    SrStructureType                   sType; /**< Structure type tag. */
    const struct SrBaseInStructure*   pNext; /**< Pointer to the next
                                                  extension structure,
                                                  or @c NULL. */
} SrBaseInStructure;

/**
 * @struct SrBaseOutStructure
 * @brief Base for mutable extensible structures (output from the API).
 *
 * Identical layout to @ref SrBaseInStructure but with a non-const
 * @c pNext so the runtime can write into extension structures.
 */
typedef struct SrBaseOutStructure {
    SrStructureType                   sType; /**< Structure type tag. */
    struct SrBaseOutStructure*        pNext; /**< Pointer to the next
                                                  extension structure,
                                                  or @c NULL. */
} SrBaseOutStructure;

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_types */

#endif /* SR_TYPES_H */
