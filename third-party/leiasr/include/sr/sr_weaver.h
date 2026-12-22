/**
 * @file sr_weaver.h
 * @brief Graphics-agnostic weaver (interlacing) operations.
 *
 * The weaver converts side-by-side stereo content into an interlaced
 * pattern suitable for Leia lightfield displays.  Weaver handles are
 * created by graphics-API-specific extension headers (e.g. sr_dx11.h,
 * sr_dx12.h, sr_gl.h) and destroyed with @ref srDestroyWeaver.
 *
 * All common operations that do not depend on a particular graphics
 * backend are declared here.
 *
 * @copyright Copyright (c) Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_weaver Weaver
 * @ingroup sr_c_api
 * @brief Graphics-agnostic weaver (interlacing) operations.
 * @{
 */

#ifndef SR_WEAVER_H
#define SR_WEAVER_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* ACT mode                                                            */
/* ------------------------------------------------------------------ */

/**
 * @enum SrACTMode
 * @brief Anti-crosstalk (ACT) filtering mode.
 *
 * ACT reduces crosstalk (ghosting) between left and right views on
 * lightfield displays.  The mode controls how the filter adapts to
 * the viewer's position.
 */
typedef enum SrACTMode {
    /** ACT filtering is disabled. */
    SR_ACT_MODE_OFF     = 0,

    /**
     * Static ACT.  A fixed filter kernel is applied regardless of the
     * viewer's tracked eye position.
     */
    SR_ACT_MODE_STATIC  = 1,

    /**
     * Dynamic ACT.  The filter kernel is continuously updated based on
     * the viewer's tracked eye position for optimal crosstalk reduction.
     */
    SR_ACT_MODE_DYNAMIC = 2,

    /** @internal Force 32-bit enum width. */
    SR_ACT_MODE_MAX_ENUM = 0x7FFFFFFF
} SrACTMode;

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Destroy a weaver and release all associated resources.
 *
 * After this call the handle is invalid and must not be passed to any
 * further API function.  It is safe to pass @c NULL, in which case the
 * call is a no-op that returns @ref SR_SUCCESS.
 *
 * @param weaver  The weaver handle to destroy, or @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is not a valid handle.
 */
SrResult SR_CALL srDestroyWeaver(SrWeaver weaver);

/* ------------------------------------------------------------------ */
/* Weaving                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Perform interlacing from the stereo source texture to the
 *        render target.
 *
 * This is the main per-frame entry point.  The weaver reads the left
 * and right views from the stereo texture that was specified at
 * creation time (or most recently bound) and writes the interlaced
 * result to the active render target.
 *
 * The caller must ensure that:
 *  - The stereo source texture contains up-to-date left / right views.
 *  - The render target is bound and sized to the display's native
 *    resolution.
 *  - No other draw calls are interleaved with the weave operation.
 *
 * If late-latching is enabled (@ref srWeaverEnableLateLatching), the
 * weaver will sample the latest available eye-tracking data at the
 * start of this call to minimise motion-to-photon latency.
 *
 * @param weaver  A valid weaver handle.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_GRAPHICS_DEVICE_LOST if the underlying
 *         graphics device has been lost.
 *
 * @note This function must be called on the same thread that owns the
 *       graphics context.
 */
SrResult SR_CALL srWeaverWeave(SrWeaver weaver);

/* ------------------------------------------------------------------ */
/* Window association                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Associate the weaver with a native window handle.
 *
 * The weaver uses the window handle to determine which display it is
 * rendering to and to track window position and size changes.  Call
 * this function whenever the application's rendering window changes.
 *
 * @param weaver  A valid weaver handle.
 * @param window  The native window handle to associate.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p window is @c NULL
 *         (on platforms where the handle is a pointer type).
 */
SrResult SR_CALL srWeaverSetWindowHandle(SrWeaver weaver,
                                         SrNativeWindowHandle window);

/* ------------------------------------------------------------------ */
/* Graphics state during the weave                                     */
/* ------------------------------------------------------------------ */
/*
 * @section sr_weaver_state Graphics state during the weave
 *
 * The weave puts the application's pipeline state back after drawing, and
 * turns the depth test off for its own draw. It leaves the stencil test to
 * the application: on Direct3D 11, Direct3D 10 and OpenGL, a stencil test the
 * application left enabled also applies to the weave. An application can use
 * that to weave only part of its target. A stencil test that rejects every
 * pixel leaves nothing woven, so an application that does not mean to mask
 * the weave should disable the stencil test, or make it always pass, before
 * weaving.
 *
 * The Direct3D 12 weave draws with its own pipeline state, so the
 * application's stencil test never applies to it. The Direct3D 9 weave turns
 * the stencil test off.
 */

/* ------------------------------------------------------------------ */
/* External display routing                                            */
/* ------------------------------------------------------------------ */
/*
 * @section sr_weaver_routing External display routing
 *
 * By default the weaver decides for itself what to weave: it finds the SR
 * display, tracks the application window against the monitors, splits the
 * window into per-monitor 2D and 3D regions, stops weaving when the woven
 * area leaves the SR display or is hidden, and votes on the lens. That is
 * the right behaviour for an application that owns its window.
 *
 * A display controller such as the DisplayXR runtime already knows which
 * monitor every window is on and which display processor serves it. For such
 * a caller the weaver's own detection is redundant and conflicts with the
 * controller's decisions. Chaining an @ref SrWeaverRoutingInfo with
 * @ref SR_WEAVER_ROUTING_EXTERNAL on the create-info of any
 * @c srCreateWeaver* call turns that detection off for that weaver:
 *
 *  - It always weaves what it is given: no "is the window on the SR
 *    display" gate, no per-monitor split. The whole input is one 3D region.
 *    A window handle of 0 is accepted; the weaver then has no window at all.
 *  - It computes the interlacing phase from the present origin set with
 *    @ref srWeaverSetPresentOrigin plus the graphics viewport, and nothing
 *    else. The caller MUST set the origin (panel-relative device pixels)
 *    before the first @ref srWeaverWeave and whenever its content moves on
 *    the panel; without one the origin is (0,0), i.e. the input fills the
 *    panel from its top-left corner. The origin is where the top-left
 *    texel of the render target lands, on every graphics API. OpenGL
 *    counts viewport rows from the bottom, so the OpenGL weaver measures
 *    the bound framebuffer object to find the top (a texture attachment
 *    needs OpenGL 4.5 or ARB_direct_state_access for that; without it,
 *    and for the default framebuffer, the target is taken to be as tall
 *    as the SR display).
 *  - It never writes the lens preference. The controller owns the lens
 *    through @ref srLensEnable / @ref srLensDisable.
 *  - It does not poll the monitor layout and does not subclass the window
 *    procedure (Windows), unless @ref SR_WEAVER_ROUTING_KEEP_DRAG_SNAP_BIT
 *    is set and a real window was given, in which case the SDK's
 *    phase-aligned window-drag handling stays on for that window.
 *
 * Calibration (correction maps) still follows the active SR display, as it
 * does for every weaver. Everything else about the weaver is unchanged:
 * eye tracking, late latching, 2D compose, simulated viewer.
 *
 * The mode is fixed at creation. A runtime that predates this structure
 * ignores it and creates an ordinary weaver; query
 * @ref SrWeaverRoutingCapabilities through @ref srGetRuntimeCapabilities to
 * find out before relying on it.
 *
 * For development, the environment variable @c SR_WEAVER_ROUTING (read in
 * the application process at weaver creation) overrides the mode:
 * @c external, @c external,keep-drag-snap or @c sdk.
 */

/**
 * @enum SrWeaverRoutingMode
 * @brief Who decides what the weaver weaves.
 */
typedef enum SrWeaverRoutingMode {
    /** The SDK decides (default): window tracking, per-monitor regions,
     *  on-display gate, lens vote. */
    SR_WEAVER_ROUTING_SDK      = 0,
    /** The caller decides: always weave the whole input, phase from the
     *  present origin, no lens vote, no monitor polling. See
     *  @ref sr_weaver_routing. */
    SR_WEAVER_ROUTING_EXTERNAL = 1,
    /** @internal Force 32-bit enum width. */
    SR_WEAVER_ROUTING_MAX_ENUM = 0x7FFFFFFF
} SrWeaverRoutingMode;

/**
 * @enum SrWeaverRoutingFlagBits
 * @brief Options for @ref SR_WEAVER_ROUTING_EXTERNAL.
 *
 * Used as a bitmask in @ref SrWeaverRoutingInfo::flags.
 */
typedef enum SrWeaverRoutingFlagBits {
    /** Keep the SDK's phase-aligned window-drag handling on the window given
     *  at creation (Windows: the @c WM_WINDOWPOSCHANGING hook). Ignored when
     *  no window was given. Has no effect on platforms without that hook;
     *  see @ref SrWeaverRoutingCapabilities::supportedFlags. */
    SR_WEAVER_ROUTING_KEEP_DRAG_SNAP_BIT = 0x00000001,
    /** @internal Force 32-bit enum width. */
    SR_WEAVER_ROUTING_FLAG_BITS_MAX_ENUM = 0x7FFFFFFF
} SrWeaverRoutingFlagBits;

/**
 * @struct SrWeaverRoutingInfo
 * @brief Chain on the @c pNext of any weaver create-info to choose the
 *        routing mode. See @ref sr_weaver_routing.
 *
 * In C++ the @c sType field defaults to @ref SR_TYPE_WEAVER_ROUTING_INFO
 * via in-class member initialization; in C use the like-named
 * function-style macro, e.g.
 * @code
 * SrWeaverRoutingInfo routing = SrWeaverRoutingInfo(.mode = SR_WEAVER_ROUTING_EXTERNAL);
 * SrWeaverCreateInfoVulkan ci = SrWeaverCreateInfoVulkan(.pNext = &routing, ...);
 * @endcode
 */
typedef struct SrWeaverRoutingInfo {
#ifdef __cplusplus
    SrStructureType     sType = SR_TYPE_WEAVER_ROUTING_INFO; /**< @ref SR_TYPE_WEAVER_ROUTING_INFO. */
    const void*         pNext = nullptr;                     /**< Pointer to an extension structure, or @c NULL. */
    SrWeaverRoutingMode mode  = SR_WEAVER_ROUTING_SDK;       /**< Routing mode. */
    SrFlags64           flags = 0;                           /**< Combination of @ref SrWeaverRoutingFlagBits. */
#else
    SrStructureType     sType;
    const void*         pNext;
    SrWeaverRoutingMode mode;
    SrFlags64           flags;
#endif
} SrWeaverRoutingInfo;

#if !defined(__cplusplus)
/**
 * @def SrWeaverRoutingInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverRoutingInfo with @c sType pre-filled and the
 *        remaining fields zero-defaulted.  C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrWeaverRoutingInfo(...)                   \
    (SrWeaverRoutingInfo){                         \
        .sType = SR_TYPE_WEAVER_ROUTING_INFO,      \
        .pNext = NULL,                             \
        .mode  = SR_WEAVER_ROUTING_SDK,            \
        .flags = 0,                                \
        __VA_ARGS__                                \
    }
#endif

/**
 * @struct SrWeaverRoutingCapabilities
 * @brief Whether this runtime honours @ref SrWeaverRoutingInfo.
 *
 * Chain it on the @c pNext of @ref SrRuntimeCapabilities before calling
 * @ref srGetRuntimeCapabilities. A runtime that predates it leaves the
 * fields as the caller initialised them (both zero), which reads as "not
 * supported".
 */
typedef struct SrWeaverRoutingCapabilities {
#ifdef __cplusplus
    SrStructureType sType           = SR_TYPE_WEAVER_ROUTING_CAPABILITIES; /**< @ref SR_TYPE_WEAVER_ROUTING_CAPABILITIES. */
    void*           pNext           = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    SrBool32        externalRouting = SR_FALSE; /**< @ref SR_TRUE if @ref SR_WEAVER_ROUTING_EXTERNAL is honoured. */
    SrFlags64       supportedFlags  = 0;        /**< The @ref SrWeaverRoutingFlagBits that have an effect here. */
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        externalRouting;
    SrFlags64       supportedFlags;
#endif
} SrWeaverRoutingCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrWeaverRoutingCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverRoutingCapabilities with @c sType pre-filled and the
 *        remaining fields zero-defaulted.  C-only.
 */
#define SrWeaverRoutingCapabilities(...)                     \
    (SrWeaverRoutingCapabilities){                           \
        .sType           = SR_TYPE_WEAVER_ROUTING_CAPABILITIES, \
        .pNext           = NULL,                             \
        .externalRouting = SR_FALSE,                         \
        .supportedFlags  = 0,                                \
        __VA_ARGS__                                          \
    }
#endif

/* ------------------------------------------------------------------ */
/* Window motion (Linux)                                               */
/* ------------------------------------------------------------------ */
/*
 * @section sr_weaver_motion Window motion on Linux
 *
 * A woven window is correct at rest at any position, because the weaver
 * reads its position every frame. While the window MOVES, a frame woven for
 * one position is painted at the next, and the 3D breaks up until the drag
 * stops. On Windows the weaver corrects every drag step itself (its window
 * procedure keeps the window on a phase-equivalent path). On Linux the
 * compositor owns the drag, so the weaver works with the GNOME Shell
 * window-geometry publisher the DisplayXR project ships
 * (@c window-geometry@displayxr.org, session bus @c org.displayxr.WindowGeometry;
 * vendor-neutral, keyed on the process id). Two mechanisms, the weaver picks
 * the best available:
 *
 *  - Drag lattice (publisher version 6+, X11 ids and Wayland surfaces alike):
 *    the weaver sends the compositor the displacements its phase snap allows
 *    and the compositor corrects every grab step to the nearest one. A few
 *    pixels of pull across the drag; coarser at a fractional desktop scale.
 *  - Move sync (publisher version 9+, native Wayland surfaces only): the
 *    weaver tags each committed frame with the position it was woven for and
 *    the compositor paints every frame exactly there. Exact.
 *
 * Nothing is needed from an application with an X11 window: the lattice is
 * on whenever the publisher is present. A native Wayland application chains
 * an @ref SrWeaverWaylandSurfaceInfo on its OpenGL or Vulkan weaver
 * create-info (window handle 0) to get both the geometry and move sync; the
 * weaver then also places the window on the SR panel from the publisher's
 * geometry, so no @ref srWeaverSetPresentOrigin is needed. While the window
 * moves, an application that renders on demand should present a frame on
 * each @ref SR_EVENT_TYPE_WEAVER_REFRESH_DUE; one that presents continuously
 * needs nothing. The weaver asks for one present per @ref srWeaverWeave.
 *
 * Off under @ref SR_WEAVER_ROUTING_EXTERNAL (the controller is the
 * compositor's client), for a weaver without a window, where no publisher is
 * running (the weaver then behaves as before), and with the development
 * override @c SR_WEAVER_MOTION=off (@c lattice keeps the lattice only; the
 * default is @c sync). @ref SrWeaverMotionCapabilities reports what this
 * runtime implements.
 */

/**
 * @struct SrWeaverWaylandSurfaceInfo
 * @brief Chain on the @c pNext of an OpenGL or Vulkan weaver create-info to
 *        bind the weaver to a native Wayland surface (Linux). See
 *        @ref sr_weaver_motion. The window handle stays 0.
 *
 * @c display is the @c wl_display* and @c surface the @c wl_surface* the
 * application presents to (GLFW: @c glfwGetWaylandDisplay / @c glfwGetWaylandWindow).
 * The weaver creates a one-pixel synchronised subsurface of it for move sync;
 * the application must not have another visible 1x1 subsurface on that
 * surface. Refused with @ref SR_ERROR_VALIDATION_FAILURE on other platforms
 * and when either pointer is NULL. A runtime that predates this structure
 * ignores it (the weaver is then windowless and never weaves); query
 * @ref SrWeaverMotionCapabilities first.
 */
typedef struct SrWeaverWaylandSurfaceInfo {
#ifdef __cplusplus
    SrStructureType sType   = SR_TYPE_WEAVER_WAYLAND_SURFACE_INFO; /**< @ref SR_TYPE_WEAVER_WAYLAND_SURFACE_INFO. */
    const void*     pNext   = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    void*           display = nullptr;  /**< The @c wl_display*. */
    void*           surface = nullptr;  /**< The @c wl_surface* presented to. */
#else
    SrStructureType sType;
    const void*     pNext;
    void*           display;
    void*           surface;
#endif
} SrWeaverWaylandSurfaceInfo;

#if !defined(__cplusplus)
/**
 * @def SrWeaverWaylandSurfaceInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverWaylandSurfaceInfo with @c sType pre-filled.
 */
#define SrWeaverWaylandSurfaceInfo(...)                  \
    (SrWeaverWaylandSurfaceInfo){                        \
        .sType   = SR_TYPE_WEAVER_WAYLAND_SURFACE_INFO,  \
        .pNext   = NULL,                                 \
        .display = NULL,                                 \
        .surface = NULL,                                 \
        __VA_ARGS__                                      \
    }
#endif

/**
 * @struct SrWeaverMotionCapabilities
 * @brief What this runtime does about window motion (@ref sr_weaver_motion).
 *
 * Chain it on the @c pNext of @ref SrRuntimeCapabilities before calling
 * @ref srGetRuntimeCapabilities; a runtime that predates it leaves the
 * fields as initialised (all @ref SR_FALSE). The fields say what the runtime
 * implements, not whether a publisher is running on this desktop.
 */
typedef struct SrWeaverMotionCapabilities {
#ifdef __cplusplus
    SrStructureType sType                 = SR_TYPE_WEAVER_MOTION_CAPABILITIES; /**< @ref SR_TYPE_WEAVER_MOTION_CAPABILITIES. */
    void*           pNext                 = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    SrBool32        waylandSurfaceBinding = SR_FALSE; /**< @ref SrWeaverWaylandSurfaceInfo is honoured. */
    SrBool32        dragLattice           = SR_FALSE; /**< The weaver keeps compositor drags on the lattice. */
    SrBool32        moveSync              = SR_FALSE; /**< The weaver move-syncs a bound Wayland surface. */
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        waylandSurfaceBinding;
    SrBool32        dragLattice;
    SrBool32        moveSync;
#endif
} SrWeaverMotionCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrWeaverMotionCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverMotionCapabilities with @c sType pre-filled and the
 *        answers zeroed ("no").
 */
#define SrWeaverMotionCapabilities(...)                        \
    (SrWeaverMotionCapabilities){                              \
        .sType                 = SR_TYPE_WEAVER_MOTION_CAPABILITIES, \
        .pNext                 = NULL,                         \
        .waylandSurfaceBinding = SR_FALSE,                     \
        .dragLattice           = SR_FALSE,                     \
        .moveSync              = SR_FALSE,                     \
        __VA_ARGS__                                            \
    }
#endif


/* ------------------------------------------------------------------ */
/* Latency control                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the weaver's latency compensation in microseconds.
 *
 * Latency compensation tells the weaver how far into the future to
 * predict the viewer's eye positions so that the interlaced image is
 * correct at photon-emission time rather than at the time of the API
 * call.
 *
 * A value of 0 disables prediction.
 *
 * @warning Prefer @ref srWeaverSetLatencyInFrames.  Calling this
 *          function pins the latency to a fixed value and turns the
 *          adaptive path @em off: the weaver otherwise derives the
 *          horizon each frame from the application's own measured
 *          frame interval plus one monitor refresh interval, which
 *          tracks changes in frame rate and refresh rate
 *          automatically.  Use this function only when a fixed
 *          horizon is genuinely wanted, such as a fixed-rate capture
 *          rig or reproducing a specific timing.
 *
 * As a scale reference, the adaptive path for a one-frame pipeline on
 * a 60 Hz display computes roughly 33000 us, and the computed value is
 * capped at 150000 us.
 *
 * @param weaver     A valid weaver handle.
 * @param latencyUs  The desired latency compensation in microseconds.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 *
 * @see srWeaverGetLatency
 * @see srWeaverSetLatencyInFrames
 */
SrResult SR_CALL srWeaverSetLatency(SrWeaver weaver, uint64_t latencyUs);

/**
 * @brief Query the weaver's current latency compensation in
 *        microseconds.
 *
 * @param weaver     A valid weaver handle.
 * @param latencyUs  Pointer to a @c uint64_t that receives the current
 *                   latency value in microseconds.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p latencyUs is @c NULL.
 *
 * @see srWeaverSetLatency
 */
SrResult SR_CALL srWeaverGetLatency(SrWeaver weaver, uint64_t* latencyUs);

/**
 * @brief Set the weaver's latency compensation in display frames.
 *
 * This is the recommended way to configure latency compensation.
 * @p frames describes the depth of the application's own render
 * pipeline; the weaver supplies the timing.
 *
 * The horizon is recomputed on every weave as
 *
 * @code
 *   latency_us = min(frames * measured_app_frame_interval
 *                        + 1 / monitor_refresh_rate,
 *                    150000)
 * @endcode
 *
 * where @c measured_app_frame_interval is a rolling mean of the
 * application's own frame interval over recent @ref srWeaverWeave
 * calls.  The additional monitor interval accounts for half a frame of
 * ready-to-presented delay plus half a frame for the average viewer
 * position while the frame is lit.
 *
 * Because both terms are re-measured continuously, the effective
 * latency follows changes in application frame rate, display refresh
 * rate and monitor without any further calls.
 *
 * @param weaver  A valid weaver handle.
 * @param frames  Depth of the application's render pipeline, in frames.
 *                A value of 0 disables prediction.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 *
 * @note Calling @ref srWeaverSetLatency afterwards switches this
 *       adaptive behaviour off until @ref srWeaverSetLatencyInFrames
 *       is called again.
 *
 * @see srWeaverSetLatency
 * @see srWeaverGetLatency
 */
SrResult SR_CALL srWeaverSetLatencyInFrames(SrWeaver weaver,
                                            uint64_t frames);

/* ------------------------------------------------------------------ */
/* Late-latching                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Enable or disable late-latching of eye-tracking data.
 *
 * When late-latching is enabled, the weaver refreshes the eye position
 * of frames that have already been submitted to the GPU but not yet
 * displayed, reducing motion-to-photon latency by the depth of the
 * render pipeline.  When disabled, each frame keeps the eye position
 * it was set up with.
 *
 * Late-latching is @em enabled by default.  An application that wants
 * it off must therefore disable it explicitly, and an A/B comparison
 * that only ever calls this function with @ref SR_TRUE compares the
 * default against itself.
 *
 * Support is not universal, and unsupported backends accept the call
 * without effect:
 *
 * - DirectX 11, OpenGL, Vulkan: supported.
 * - DirectX 12, DirectX 10, DirectX 9: not implemented.  This function
 *   succeeds but does nothing, and @ref srWeaverIsLateLatchingEnabled
 *   reports @ref SR_FALSE.
 *
 * @warning Vulkan additionally requires the application to call
 *          @ref srWeaverWeaveSubmittedVulkan (sr_vk.h) after submitting
 *          the weave command buffer, with the queue it was submitted
 *          on.  Without that call the Vulkan weaver silently performs
 *          no late-latching.
 *
 * @note A @c lateLatching key in the device configuration pins the
 *       setting, in which case this function has no effect regardless
 *       of backend.
 *
 * @param weaver  A valid weaver handle.
 * @param enable  @ref SR_TRUE to enable late-latching, @ref SR_FALSE
 *                to disable it.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 *
 * @see srWeaverIsLateLatchingEnabled
 */
SrResult SR_CALL srWeaverEnableLateLatching(SrWeaver weaver,
                                            SrBool32 enable);

/**
 * @brief Query whether late-latching is currently enabled.
 *
 * @note This reports the configured state, not whether late-latching
 *       is actually taking effect.  On Vulkan without
 *       @ref srWeaverWeaveSubmittedVulkan, or when fewer than two
 *       frames are in flight, this can report @ref SR_TRUE while no
 *       late-latching occurs.  To confirm the effect, use the weaver debug pattern
 *       that draws the pre- and post-latch positions.
 *
 * @param weaver   A valid weaver handle.
 * @param enabled  Pointer to an @ref SrBool32 that receives the
 *                 current state.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p enabled is @c NULL.
 *
 * @see srWeaverEnableLateLatching
 */
SrResult SR_CALL srWeaverIsLateLatchingEnabled(SrWeaver weaver,
                                               SrBool32* enabled);

/* ------------------------------------------------------------------ */
/* sRGB conversion                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Configure sRGB gamma conversion applied by the weaver.
 *
 * Controls whether sRGB-to-linear conversion is performed when
 * reading the source texture and/or linear-to-sRGB conversion when
 * writing the render target. This applies to every output the weaver
 * produces, both while interlacing and on the non-weaving (blit) path
 * used when tracking is lost or a region is 2D.
 *
 * Set both to @ref SR_FALSE when the application already manages
 * gamma in its own pipeline or when using sRGB-format textures that
 * are converted automatically by the GPU.
 *
 * @param weaver  A valid weaver handle.
 * @param read    @ref SR_TRUE to convert from sRGB to linear when
 *                reading the source texture.
 * @param write   @ref SR_TRUE to convert from linear to sRGB when
 *                writing the render target.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetShaderSRGBConversion(SrWeaver weaver,
                                                 SrBool32 read,
                                                 SrBool32 write);

/* ------------------------------------------------------------------ */
/* Eye position prediction                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Retrieve the predicted left and right eye positions.
 *
 * The returned positions are the tracker's best estimate of where the
 * viewer's eyes will be at photon-emission time, taking the
 * configured latency compensation into account.  Coordinates are in
 * display-relative millimetres with the origin at the centre of the
 * display surface.
 *
 * @param weaver  A valid weaver handle.
 * @param left    Pointer that receives the predicted left-eye
 *                position. Must not be @c NULL.
 * @param right   Pointer that receives the predicted right-eye
 *                position. Must not be @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p left or @p right
 *         is @c NULL.
 * @return @ref SR_ERROR_PLATFORM_DISCONNECTED while the connection to
 *         the SR platform is down (e.g. the SR Service restarted): the
 *         positions would be stale. Recreating the instance and weaver
 *         always recovers; a runtime whose client reconnects on its own
 *         re-subscribes and the call succeeds again once it has. The viewer's
 *         eyes merely not being tracked is not an error and keeps
 *         returning @ref SR_SUCCESS with positions animating toward
 *         the display default.
 */
SrResult SR_CALL srWeaverGetPredictedEyePositions(SrWeaver weaver,
                                                  SrPoint3f* left,
                                                  SrPoint3f* right);

/* ------------------------------------------------------------------ */
/* Contrast                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the interlacing contrast level.
 *
 * The contrast parameter adjusts the sharpness of the view separation.
 * Values are clamped to the range [0.0, 1.0].  A value of 1.0
 * produces maximum view separation; 0.0 produces a flat (blended)
 * image.
 *
 * @param weaver    A valid weaver handle.
 * @param contrast  Desired contrast in the range [0.0, 1.0].
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 *
 * @see srWeaverGetContrast
 */
SrResult SR_CALL srWeaverSetContrast(SrWeaver weaver, float contrast);

/**
 * @brief Query the current interlacing contrast level.
 *
 * @param weaver    A valid weaver handle.
 * @param contrast  Pointer to a @c float that receives the current
 *                  contrast value.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p contrast is @c NULL.
 *
 * @see srWeaverSetContrast
 */
SrResult SR_CALL srWeaverGetContrast(SrWeaver weaver, float* contrast);

/* ------------------------------------------------------------------ */
/* Anti-crosstalk mode                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the anti-crosstalk (ACT) filtering mode.
 *
 * @param weaver  A valid weaver handle.
 * @param mode    The desired @ref SrACTMode.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p mode is not a
 *         recognised @ref SrACTMode value.
 *
 * @see srWeaverGetACTMode
 */
SrResult SR_CALL srWeaverSetACTMode(SrWeaver weaver, SrACTMode mode);

/**
 * @brief Query the current anti-crosstalk (ACT) filtering mode.
 *
 * @param weaver  A valid weaver handle.
 * @param mode    Pointer to an @ref SrACTMode that receives the
 *                current mode.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p mode is @c NULL.
 *
 * @see srWeaverSetACTMode
 */
SrResult SR_CALL srWeaverGetACTMode(SrWeaver weaver, SrACTMode* mode);

/*!
 * @brief Panel-space present origin for subsequent weaves.
 *
 * Sets the panel-pixel origin where the woven result is presented, which the
 * weaver uses to align its interlacing to the display. This replaces the
 * window-position term otherwise derived from the window handle (unavailable on
 * Linux/Wayland). The effective
 * origin is (panelXPx + viewportX, panelYPx + viewportY): the live graphics
 * viewport offset still contributes, and the draw viewport still controls where
 * output is rasterized. Coordinates are device pixels in the desktop's frame
 * (rotation applied, as @ref srDisplayGetLocation reports it), origin at the
 * top-left of the SR display this weaver weaves for: the display it was bound
 * to with SrDisplayBindingInfo, else the active one.
 *
 * Those are **device** pixels -- the panel's own addressable pixels, as
 * @ref sr_units in sr_display.h requires of every geometry in this SDK. This is
 * the single most likely thing for an integrator to get wrong here, because the
 * callers who need this function are exactly the ones who cannot use a window
 * handle, and the geometry sources available to them often report logical
 * coordinates: a process that is not per-monitor DPI aware is given
 * DPI-virtualized positions by Windows, which are two-thirds of the device value
 * on a panel at 150% scaling; on Linux a compositor-side window-geometry
 * service typically reports the compositor's logical space, half the device
 * value on a panel at scale 2.0. A scaled origin is not a proportionally small error -- the
 * displacement it implies lands the interlace on a lattice that is not the
 * panel's, and the result looks plausible rather than broken. Convert before
 * calling.
 *
 * Use this when there is no usable window handle to derive the position from --
 * an offscreen canvas, a compositor that owns the present, or a platform that
 * does not report window position. Without it the window handle is the only
 * channel for that information, so a caller without a window cannot express it
 * and the interlacing phase has nothing to anchor to.
 *
 * Default (unset) = current behavior. Sticky: applies to all subsequent
 * @ref srWeaverWeave calls until changed. Fully backward-compatible.
 *
 * @param weaver   The weaver handle.
 * @param panelXPx X origin in device pixels, relative to the SR display's
 *                 top-left: a desktop X minus the @c left of
 *                 @ref srDisplayGetLocation for the bound display (the active
 *                 one when unbound), in that function's frame, with
 *                 the display rotation already applied. Not the unrotated
 *                 panel frame: do not undo the rotation first, the runtime
 *                 does that.
 * @param panelYPx Y origin, same frame as @p panelXPx: a desktop Y minus the
 *                 @c top of @ref srDisplayGetLocation, rotation applied.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is null.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the runtime predates this call.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the weaver lacks the capability.
 */
SrResult SR_CALL srWeaverSetPresentOrigin(SrWeaver weaver, int32_t panelXPx, int32_t panelYPx);
/* ------------------------------------------------------------------ */
/* Phase-aligned window positions                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Adjust a proposed window position onto the lenticular phase grid.
 *
 * A window whose origin sits at an arbitrary pixel puts the interlace pattern
 * at an arbitrary phase, so moving it a pixel at a time makes the phase walk
 * and the 3D image fight the motion. Snapping the origin to a position whose
 * phase matches where the drag started keeps the image still while the window
 * moves.
 *
 * This is a pure function of coordinates. It needs no window handle, installs
 * no message hook, and has no thread affinity, so it can be called by whoever
 * owns the window -- including a different process from the one that owns the
 * weaver. Every lens parameter stays inside the runtime; the caller supplies
 * only positions.
 *
 * Coordinates are absolute screen pixels, the same frame of reference
 * @ref srDisplayGetLocation reports in. No translation is required of the
 * caller on any display orientation: the phase search itself works in a
 * canonical landscape space, and this function converts into and out of it
 * using the orientation the weaver is currently weaving for. A rotated or
 * flipped panel is handled inside the runtime.
 *
 * Which origin that frame has does not actually matter, and a caller should
 * not go out of its way to supply one. Only the displacement between origin
 * and target enters the phase search -- the reference phase and the candidate
 * phase shift together, so any constant common to both cancels exactly. Desktop
 * coordinates and panel-relative coordinates therefore give the same window,
 * and the lattice is anchored to where the drag started rather than to the
 * panel. What must hold is that @p originX / @p originY and @p targetX /
 * @p targetY are in the *same* frame; converting one and not the other is the
 * one way to get this wrong.
 *
 * They must also be *device* pixels -- the panel's own addressable pixels, as
 * @ref sr_units in sr_display.h requires of every geometry in this SDK. A scale
 * factor does not cancel the way a translation does, so on a desktop scaled to
 * anything other than 100% -- 200% as much as 125% or 150% -- a caller that
 * passes logical pixels scales the displacement and snaps onto a lattice that is
 * not the panel's -- plausibly, and therefore invisibly.
 * Converting from a logical or DPI-virtualized coordinate space is the caller's
 * job and must happen before the value arrives here.
 *
 * Note that the snap preserves the phase the window already had; it does not
 * search for a good one. A window that starts badly phased stays badly phased
 * and still reports @ref SR_SUCCESS.
 *
 * That is worth stating explicitly because the failure mode is invisible. On an
 * ordinary landscape display the conversion is the identity, so a caller that
 * passed coordinates in the wrong frame would see perfect results everywhere it
 * was tested and wrong ones only on a customer's rotated screen.
 *
 * The search is a few pixels around @p targetX / @p targetY -- the same window
 * the weaver uses for the drags it handles itself -- so the result is never far
 * from what was asked for.
 *
 * @param weaver   A valid weaver handle.
 * @param originX  Where the drag started, in absolute screen device pixels
 *                 (the frame of @ref srDisplayGetLocation, rotation already
 *                 applied by the desktop). Not the unrotated panel frame: do
 *                 not undo the display rotation first, the runtime does that.
 * @param originY  Where the drag started, same frame as @p originX.
 * @param targetX  The proposed position, in the same frame as the origin
 *                 pair: screen device pixels, rotation already applied.
 * @param targetY  The proposed position, same frame as @p targetX.
 * @param pX       Receives the snapped X. Written on every outcome below
 *                 except @ref SR_ERROR_VALIDATION_FAILURE, which is the one
 *                 case where there is nowhere to write it.
 * @param pY       Receives the snapped Y. Same guarantee as @p pX.
 *
 * @return @ref SR_SUCCESS when a position was found; @p pX / @p pY hold it.
 * @return @ref SR_DECLINED when the runtime could not snap -- typically because
 *         it has no usable viewing distance yet. @p pX / @p pY are set to the
 *         target, so the caller can proceed regardless, but the distinction is
 *         reported rather than hidden: an unsnapped position returned as
 *         success is indistinguishable from a snap that had nothing to correct.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the weaver cannot report the
 *         display orientation, which the snap cannot be correct without.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is @c NULL.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pX or @p pY is @c NULL.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED when built against a runtime that
 *         predates this call. Handled the same way as @ref SR_DECLINED: the
 *         target is returned unchanged, so an application can call this
 *         unconditionally and still run on an older runtime.
 */
SrResult SR_CALL srWeaverSnapToPhase(SrWeaver weaver,
                                     int32_t  originX, int32_t originY,
                                     int32_t  targetX, int32_t targetY,
                                     int32_t* pX,      int32_t* pY);
/* ------------------------------------------------------------------ */
/* Anti-crosstalk coefficients                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the constant anti-crosstalk coefficient.
 *
 * Cancels the part of the leakage between the two views that does not
 * depend on where the viewer is.  Applied only when the ACT mode is
 * @ref SR_ACT_MODE_STATIC or @ref SR_ACT_MODE_DYNAMIC.
 *
 * The value is a fraction, not a percentage: a display that leaks 2.5%
 * of one view into the other takes 0.025 here.
 *
 * @note A configuration reload overrides whatever was set here.  That
 *       precedence is deliberate -- an edit to the display's calibration
 *       should win over a value an application never customised -- so an
 *       application that does customise it is expected to call this every
 *       frame.
 *
 * @param weaver  A valid weaver handle.
 * @param factor  Constant coefficient, as a fraction.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the runtime's weaver
 *         does not expose the anti-crosstalk settings.
 *
 * @see srWeaverGetCrosstalkStaticFactor, srWeaverSetACTMode
 */
SrResult SR_CALL srWeaverSetCrosstalkStaticFactor(SrWeaver weaver, float factor);

/**
 * @brief Query the constant anti-crosstalk coefficient.
 *
 * @param weaver  A valid weaver handle.
 * @param factor  Pointer to a @c float that receives the coefficient.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p factor is @c NULL.
 *
 * @see srWeaverSetCrosstalkStaticFactor
 */
SrResult SR_CALL srWeaverGetCrosstalkStaticFactor(SrWeaver weaver, float* factor);

/**
 * @brief Set the position-dependent anti-crosstalk coefficient.
 *
 * Cancels the part of the leakage that grows with viewing angle and
 * distance; its effect adds to the constant coefficient.  Applied only
 * when the ACT mode is @ref SR_ACT_MODE_DYNAMIC.
 *
 * The value is a fraction, not a percentage.  The same reload precedence
 * described for @ref srWeaverSetCrosstalkStaticFactor applies.
 *
 * @param weaver  A valid weaver handle.
 * @param factor  Position-dependent coefficient, as a fraction.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the runtime's weaver
 *         does not expose the anti-crosstalk settings.
 *
 * @see srWeaverGetCrosstalkDynamicFactor, srWeaverSetACTMode
 */
SrResult SR_CALL srWeaverSetCrosstalkDynamicFactor(SrWeaver weaver, float factor);

/**
 * @brief Query the position-dependent anti-crosstalk coefficient.
 *
 * @param weaver  A valid weaver handle.
 * @param factor  Pointer to a @c float that receives the coefficient.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p factor is @c NULL.
 *
 * @see srWeaverSetCrosstalkDynamicFactor
 */
SrResult SR_CALL srWeaverGetCrosstalkDynamicFactor(SrWeaver weaver, float* factor);

/* ------------------------------------------------------------------ */
/* Phase centre                                                        */
/* ------------------------------------------------------------------ */
/* On Linux the configured values this block and the weave pattern below
 * start from and fall back to are the weaver's device configuration:
 * @c phc_adjust from Devices/<serial>/3dstack_user.ini (0 without one) and
 * @c pattern from player.ini / Devices/<serial>/weaver.ini.  Neither call
 * writes any file.                                                      */

/**
 * @brief Set the phase centre adjustment.
 *
 * The phase centre decides which of the two views each subpixel is
 * steered to.  It is calibrated per panel and adjusted per device
 * (@c phc_adjust in @c sr_config.ini); this moves it at runtime, which
 * is what a tuning tool needs in order to let a viewer find the right
 * value by looking at the panel.
 *
 * The value is in units of the lens cycle and REPLACES the configured
 * @c phc_adjust rather than adding to it: 0 leaves the calibration
 * alone, and 0.5 lands exactly one half-period out, which swaps the two
 * views.  Values outside [-0.5, 0.5] merely wrap.
 *
 * @note A configuration reload overrides whatever was set here, on the
 *       same precedence as @ref srWeaverSetCrosstalkStaticFactor, so an
 *       application that customises it calls this every frame.
 *
 * @param weaver  A valid weaver handle.
 * @param adjust  Phase offset, in units of the lens cycle.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the runtime's weaver
 *         does not expose the phase centre.
 *
 * @see srWeaverGetPhaseCenterAdjust
 */
SrResult SR_CALL srWeaverSetPhaseCenterAdjust(SrWeaver weaver, float adjust);

/**
 * @brief Query the phase centre adjustment in effect.
 *
 * Returns the configured @c phc_adjust until something sets it, which
 * makes it the honest starting point for a tool that means to offer the
 * viewer what the device is actually using.
 *
 * @param weaver  A valid weaver handle.
 * @param adjust  Pointer to a @c float that receives the offset.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p adjust is @c NULL.
 *
 * @see srWeaverSetPhaseCenterAdjust
 */
SrResult SR_CALL srWeaverGetPhaseCenterAdjust(SrWeaver weaver, float* adjust);

/* ------------------------------------------------------------------ */
/* Weave pattern                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Choose what the weaver draws: normal weaving, or a test image.
 *
 * 0 is normal weaving of the supplied texture.  Non-zero values select
 * a built-in test image and ignore the texture; the fractional part
 * parameterises some of them.
 *
 * Without this the pattern comes from the device's configuration, and
 * some products ship a non-zero one.  An application that supplies its
 * own target -- a calibration tool, say -- would then have that target
 * silently replaced by a test image that does not respond to anything
 * it sets, with nothing reported as an error.  Calling this with 0 is
 * how such an application says what it is actually drawing.
 *
 * @note Unlike @ref srWeaverSetCrosstalkStaticFactor and
 *       @ref srWeaverSetPhaseCenterAdjust, this is @em not overridden by
 *       a configuration reload.  Those are calibration, where an edit to
 *       the device's file should win.  This says what the application is
 *       rendering, which a file changing underneath must not replace.
 *
 * @par Calibration patterns (Vulkan weaver)
 * - @c 9: vertical bars every 15 mm from the panel centre, a green 2D
 *   line through each bar position; the bars are woven from the eye
 *   phase, so a calibrated display shows each bar on (one-eye viewing)
 *   or symmetric about (both eyes) its line.  @c 9 + f spaces the bars
 *   100 f mm apart instead (9.075 = 7.5 mm).  This is the
 *   calibration suite's pattern A', not the older pattern 9 of the
 *   Direct3D weaver.
 * - @c 12 + z: zone plate, z the zoom.
 *
 * @param weaver  A valid weaver handle.
 * @param pattern The pattern to weave.  0 for normal weaving.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the runtime's weaver
 *         does not expose the pattern.
 *
 * @see srWeaverGetPattern
 */
SrResult SR_CALL srWeaverSetPattern(SrWeaver weaver, float pattern);

/**
 * @brief Query the pattern the weaver is drawing.
 *
 * Returns the override if @ref srWeaverSetPattern has been called, and
 * the configured pattern otherwise -- so it answers "what is on the
 * screen", not "what was asked for".
 *
 * @param weaver  A valid weaver handle.
 * @param pattern Pointer to a @c float that receives the pattern.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pattern is @c NULL.
 *
 * @see srWeaverSetPattern
 */
SrResult SR_CALL srWeaverGetPattern(SrWeaver weaver, float* pattern);

/* ------------------------------------------------------------------ */
/* Absolute target time                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Tell the weaver when the frame it is weaving reaches the panel.
 *
 * @ref srWeaverSetLatency and @ref srWeaverSetLatencyInFrames both take a
 * duration measured from an unspecified "now".  This takes the instant
 * itself.  A compositor that measures its own weave-to-scanout residual
 * knows that instant; expressing it as a duration means subtracting the
 * caller's idea of now from the SDK's, and the SDK samples its clock
 * further down the weave, so the two are never the same moment.  The
 * difference lands directly on the predicted eye position.  Passing the
 * target whole removes that subtraction.
 *
 * @par Clock
 * @p targetTimeUs is microseconds since system start -- on Windows derived
 * from @c QueryPerformanceCounter.  It is the same clock as
 * @ref SrEyePair::timeUs, and @ref srGetTimeUs reads it.  It is @b not a
 * wall clock: a value derived from @c time() or an epoch-based timestamp
 * asks the predictor to extrapolate decades ahead and will be clamped.
 * Always build the target from @ref srGetTimeUs:
 *
 * @code
 * uint64_t now = 0;
 * srGetTimeUs(instance, &now);
 * srWeaverSetTargetTime(weaver, now + measuredWeaveToScanoutUs);
 * srWeaverWeave(weaver);
 * @endcode
 *
 * @par Precedence and clearing
 * The target is sticky and, while set, overrides both
 * @ref srWeaverSetLatency and @ref srWeaverSetLatencyInFrames.  Passing 0
 * clears it and restores whichever of those two was previously in effect,
 * rather than reverting to a default -- clearing an override gives back
 * what the override replaced.
 *
 * @par What it affects
 * Both of the weaver's predictors: the one positioning the lens, and the
 * one behind @ref srWeaverGetPredictedEyePositions.  Supplying a target is
 * what makes those two agree on a single instant; without one they are
 * predicted to times that differ by a fixed 8.33 ms, correct only at 60 Hz.
 * The separate @ref srEyeTrackerPredict handle is unaffected.
 *
 * @param weaver        A valid weaver handle.
 * @param targetTimeUs  Absolute target in microseconds, or 0 to clear.
 *                      A target already in the past is treated as a zero
 *                      horizon rather than an error; one more than 150 ms
 *                      ahead is clamped to 150 ms.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function, or does not provide it on this
 *         platform (only the Windows runtime does today).
 *
 * @note @ref srWeaverGetLatency reports the horizon the target resolved to
 *       on the last weave.  That readback is the way to confirm a target
 *       was accepted: weaving looks correct either way, because a weaver
 *       that ignored it simply falls back to the configured latency.
 *
 * @see srGetTimeUs
 * @see srWeaverGetLatency
 * @see srWeaverSetLatency
 */
SrResult SR_CALL srWeaverSetTargetTime(SrWeaver weaver, uint64_t targetTimeUs);

/* ------------------------------------------------------------------ */
/* 2D layer compose                                                    */
/* ------------------------------------------------------------------ */

/**
 * @enum SrWeaverComposeOrder
 * @brief Where an application-supplied 2D layer goes relative to the
 *        woven views.
 *
 * A compositor that draws 2D content (page chrome, text, UI) over a 3D
 * region normally paints it after @ref srWeaverWeave, on top of the
 * interlaced output.  Handing the flattened layer to the weaver instead
 * lets the weaver composite it inside its own pass.  With
 * @ref SR_COMPOSE_ORDER_2D_OVER the result is pixel-for-pixel what the
 * post-weave paint produces today; owning the composite is what later
 * lets the weaver filter the layer for the lens.
 *
 * The layer itself is supplied per frame by a graphics-API-specific
 * function: @ref srWeaverSetComposeInputsDX11, @ref srWeaverSetComposeInputsGL
 * or @ref srWeaverSetComposeInputsVulkan.
 */
typedef enum SrWeaverComposeOrder {
    /** Compose off: the weaver ignores any layer.  Today's behaviour, and
     *  the default. */
    SR_COMPOSE_ORDER_NONE     = 0,

    /** The 2D layer is blended over the woven views (anti-crosstalk
     *  included), in encoded space:
     *  @code out = layer.rgb + (1 - layer.a) * encode(weave(L, R)) @endcode */
    SR_COMPOSE_ORDER_2D_OVER  = 1,

    /** The 2D layer is blended BENEATH the woven views, wherever their alpha
     *  leaves coverage, in encoded space:
     *  @code out = encode(weave(L, R)) + (1 - weave(L.a, R.a)) * layer.rgb @endcode
     *  The views are taken as premultiplied; their alpha is woven exactly
     *  as their colour is (each subpixel takes the alpha of the view it
     *  shows), and the layer is filtered for the lens as for
     *  @ref SR_COMPOSE_ORDER_2D_OVER.  Opaque views, or views without an
     *  alpha channel, give the plain weave; where the layer is empty the
     *  transparent part stays black, as it would without a layer.  Output
     *  alpha is 1.0.  A runtime that predates this order rejects it with
     *  @ref SR_ERROR_FEATURE_NOT_SUPPORTED, so probe once and fall back to
     *  @ref SR_COMPOSE_ORDER_2D_OVER. */
    SR_COMPOSE_ORDER_2D_UNDER = 2,

    /** Composites exactly as @ref SR_COMPOSE_ORDER_2D_OVER, and also writes
     *  the filtered 2D coverage into the output alpha on every pixel the
     *  compose writes: the maximum of the three channels' filtered layer
     *  alpha, so 0 where there is no 2D.  Clients that need opaque 3D
     *  pixels decide that from their own 3D content, not from this alpha.
     *  A frame woven without a layer, and every other order, writes alpha
     *  1.0 as before.  A runtime that predates this value rejects it with
     *  @ref SR_ERROR_VALIDATION_FAILURE, so probe once and fall back to
     *  @ref SR_COMPOSE_ORDER_2D_OVER. */
    SR_COMPOSE_ORDER_2D_OVER_COVERAGE = 3,

    /** @internal Force 32-bit enum width. */
    SR_COMPOSE_ORDER_MAX_ENUM = 0x7FFFFFFF
} SrWeaverComposeOrder;

/**
 * @brief Choose whether and how the weaver composites a 2D layer.
 *
 * Sticky: it stays in effect until changed, across frames.  The layer
 * itself is NOT sticky -- it has to be supplied again for every frame
 * (see @ref srWeaverSetComposeInputsDX11), so a frame without one weaves
 * exactly as with @ref SR_COMPOSE_ORDER_NONE.
 *
 * @par Compose rule
 * For @ref SR_COMPOSE_ORDER_2D_OVER the weaver computes, per output
 * pixel and after the weave including anti-crosstalk,
 * @code out = layer.rgb + (1 - layer.a) * encode(weave(L, R)) @endcode
 * where @c encode is the transfer curve the weaver writes its output
 * with, and @c layer is the texel under the pixel.  The blend happens in
 * encoded space because that is where a post-weave paint blends, so a
 * semi-transparent layer looks the same as it does today.
 * @ref SR_COMPOSE_ORDER_2D_UNDER blends in the same space with the roles
 * swapped: the premultiplied woven views over the layer.  Under
 * @ref SR_COMPOSE_ORDER_2D_OVER_COVERAGE the output alpha is the filtered
 * 2D coverage on every pixel (0 where there is no 2D); clients that need
 * opaque 3D pixels decide that from their own 3D content, not from this
 * alpha.  Every other order writes alpha 1.0.
 *
 * @param weaver  A valid weaver handle.
 * @param order   One of @ref SrWeaverComposeOrder.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p order is not a value of
 *         @ref SrWeaverComposeOrder known to the installed runtime (a
 *         runtime older than @ref SR_COMPOSE_ORDER_2D_OVER_COVERAGE
 *         returns this for it).
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED when this weaver's backend
 *         cannot compose (Direct3D 11, OpenGL and Vulkan can in this version), and for
 *         @ref SR_COMPOSE_ORDER_2D_UNDER from a backend that cannot compose
 *         under (only Direct3D 11 can) or a runtime that predates it.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.  An application should then paint its
 *         2D layer after @ref srWeaverWeave, as before.
 *
 * @see srWeaverSetComposeInputsDX11
 */
SrResult SR_CALL srWeaverSetComposeOrder(SrWeaver weaver, SrWeaverComposeOrder order);

/**
 * @brief Tell the weaver that this frame's 2D layer is unchanged from the
 *        previous frame's, so it may skip re-filtering it.
 *
 * While tracking, the weaver filters the composed 2D layer for the lens
 * in a pass of its own before the weave (see
 * @ref srWeaverSetComposeInputsDX11).  A page that is static for many
 * frames does not need that pass every frame.  Passing @c SR_TRUE lets
 * the weaver reuse the filtered layer it produced earlier instead, PROVIDED
 * that every frame since then also said @c SR_TRUE (or named its changed
 * areas, see @ref srWeaverSetComposeLayerDirtyRects), that the layer has
 * the same size, the viewport is the same, the filter strength is
 * unchanged (@ref srWeaverSetComposeFilterStrength), and that the lens as
 * this viewer sees it still matches: its period, slant and colour cycle
 * each within 1 % of the filtered ones (a seated viewer's head sway stays
 * well inside that).  Otherwise it filters the layer again, so @c SR_TRUE
 * is never less correct than the default, only faster.
 *
 * Every backend also re-filters on a changed pixel layout, display
 * orientation or configuration, so a rotation needs no action from the
 * client.  Direct3D 11 also requires the same layer format; OpenGL and
 * Vulkan also require the same layer texture or image.
 *
 * "Unchanged" means that the layer has the same pixels as the previous
 * submitted layer, whichever texture holds them: a client that submits
 * from a ring of textures keeps the reuse.  Where a zone map is passed
 * (see @ref srWeaverSetComposeInputsDX11), a frame whose zone map changed
 * is not unchanged: mark it changed, or name the changed area with
 * @ref srWeaverSetComposeLayerDirtyRects.
 *
 * This frame only, like the layer itself: the flag is cleared at the end
 * of the next @ref srWeaverWeave, and the default is @c SR_FALSE.  Without
 * this call the layer is filtered on every composed frame, which is always
 * correct for a client that re-renders into the same texture.  Calling it
 * without a layer, or with compose off, is accepted and has no effect.
 * If both this and @ref srWeaverSetComposeLayerDirtyRects are called for
 * one frame, the last call wins.
 *
 * A client that uses this call (passes @c SR_TRUE at least once) also
 * enables the weaver's motion mode:
 * after three consecutive frames declared changed, the layer is filtered
 * on a coarser grid (softer while it moves) and sharpened to the exact
 * result within a few frames of the first unchanged frame.  A client that
 * never calls it always gets the exact filter.
 *
 * @param weaver     A valid weaver handle.
 * @param unchanged  @c SR_TRUE if the layer's content equals the previous
 *                   frame's, @c SR_FALSE otherwise.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED when this weaver's backend
 *         cannot compose (Direct3D 11, OpenGL and Vulkan can in this version).
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function; the layer is then filtered every frame,
 *         which is correct, so the call can simply be ignored.
 *
 * @note Call on the thread that calls @ref srWeaverWeave.
 *
 * @see srWeaverSetComposeInputsDX11
 */
SrResult SR_CALL srWeaverSetComposeLayerUnchanged(SrWeaver weaver, SrBool32 unchanged);

/**
 * @brief Strength value that returns the 2D lens filter to the runtime's
 *        default; see @ref srWeaverSetComposeFilterStrength.
 */
#define SR_COMPOSE_FILTER_STRENGTH_DEFAULT (-1.0f)

/**
 * @brief Choose how strongly the weaver filters the composed 2D layer for
 *        the lens.
 *
 * While tracking, the weaver filters the 2D layer (see
 * @ref srWeaverSetComposeInputsDX11) so that it reads cleanly through the
 * lens instead of breaking up into colour fringes and beading.  The
 * strength trades sharpness against that artefact:
 *
 * - @c 0: no lens filtering; each pixel shows the texel under it.
 * - @c 0.5: luminance is filtered over one lens period along a single row,
 *   colour over the full lens cell (one lens period by one colour cycle).
 * - @c 1: luminance and colour alike are filtered over the full cell.
 *
 * Between 0.5 and 1 the luminance extent grows linearly from one row to
 * the full colour cycle; below 0.5 the result mixes toward the unfiltered
 * texel.  The runtime default is 0.6, unless the display's configuration
 * sets another; the configured fine-tuning parameters, if any, still
 * override what a strength implies, whichever strength is in effect.
 *
 * Sticky, per weaver: the value applies to every following frame of this
 * weaver until it is changed, and may be set at any time, including before
 * any compose inputs exist.  A value set here takes precedence over the
 * runtime default.  Any negative value, such as
 * @ref SR_COMPOSE_FILTER_STRENGTH_DEFAULT, returns to the runtime default.
 * Most applications should not call this: set it only when you know the
 * content, for example small text that needs the sharpest legible result.
 *
 * @param weaver    A valid weaver handle.
 * @param strength  0 to 1, or a negative value for the runtime default.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p strength is NaN or greater
 *         than 1; the strength in effect is unchanged.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED when this weaver's backend
 *         cannot compose (Direct3D 11, OpenGL and Vulkan can in this version).
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function; the runtime default then applies.
 *
 * @see srWeaverSetComposeInputsDX11
 */
SrResult SR_CALL srWeaverSetComposeFilterStrength(SrWeaver weaver, float strength);

/* ------------------------------------------------------------------ */
/* Simulated viewer                                                    */
/* ------------------------------------------------------------------ */

/**
 * @struct SrSimulatedViewer
 * @brief A fixed eye pair for @ref srWeaverSetSimulatedViewer.
 *
 * Positions are in millimetres, in the coordinate frame
 * @ref srWeaverGetPredictedEyePositions reports.  In C++ the @c sType
 * field defaults to @ref SR_TYPE_SIMULATED_VIEWER via in-class member
 * initialization; in C use the like-named function-style macro.
 */
typedef struct SrSimulatedViewer {
#ifdef __cplusplus
    SrStructureType sType    = SR_TYPE_SIMULATED_VIEWER; /**< @ref SR_TYPE_SIMULATED_VIEWER. */
    const void*     pNext    = nullptr;                  /**< Pointer to an extension structure, or @c NULL. */
    SrPoint3f       leftEye  = {};                       /**< Left eye position, in millimetres. */
    SrPoint3f       rightEye = {};                       /**< Right eye position, in millimetres. */
#else
    SrStructureType sType;
    const void*     pNext;
    SrPoint3f       leftEye;
    SrPoint3f       rightEye;
#endif
} SrSimulatedViewer;

#if !defined(__cplusplus)
/**
 * @def SrSimulatedViewer
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrSimulatedViewer with @c sType pre-filled and the remaining
 *        fields zero-defaulted.  C-only.
 */
#define SrSimulatedViewer(...)                     \
    (SrSimulatedViewer){                           \
        .sType    = SR_TYPE_SIMULATED_VIEWER,      \
        .pNext    = NULL,                          \
        .leftEye  = { 0.0f, 0.0f, 0.0f },          \
        .rightEye = { 0.0f, 0.0f, 0.0f },          \
        __VA_ARGS__                                \
    }
#endif

/**
 * @brief Weave for a simulated viewer: a fixed eye pair in place of the
 *        tracked one.
 *
 * Meant for unattended tests, continuous integration and performance
 * runs, which need the real weave with nobody in front of the display.
 * While a simulated viewer is set, this weaver behaves exactly as if
 * those eyes were tracked: it weaves for them (never the not-tracking
 * fallback the display's configuration may select), composes and filters
 * a 2D layer for them, and sets the lens phase for them.  The eyes are
 * used as given, without latency prediction or filtering, and
 * @ref srWeaverGetPredictedEyePositions returns them.
 *
 * Sticky, per weaver, and never persisted: it lasts until it is changed
 * or cleared, or the weaver is destroyed.  Other weavers and other
 * processes keep using the tracked viewer, and the platform's tracking
 * state and events are unaffected: they still report whether a real
 * viewer is seen.
 *
 * A process that does not call this function can set the environment
 * variable @c SR_SIMULATED_VIEWER to @c "x,y,z,ipd": the head centre and
 * the interpupillary distance in millimetres, in the same frame, with the
 * eyes level along x.  It is read when each weaver is created; a
 * malformed value is ignored and logged.  A call to this function
 * replaces it, and passing @c NULL returns to the tracked viewer, not to
 * the environment's value, or to the runtime's pinned nominal viewer for a
 * weaver bound to a non-active display whose tracker bind was refused
 * (@ref sr_eye_tracker_binding).  The runtime logs each switch on and off.
 *
 * @param weaver   A valid weaver handle.
 * @param pViewer  The eye pair, or @c NULL to return to the tracked viewer
 *                 (or the pinned nominal viewer, see above).
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pViewer has the wrong
 *         @c sType, a coordinate that is not finite, or eyes no more than
 *         1 mm apart; the viewer in effect is unchanged.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED when this weaver's backend
 *         cannot simulate a viewer.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 *
 * @see srWeaverGetPredictedEyePositions
 */
SrResult SR_CALL srWeaverSetSimulatedViewer(SrWeaver weaver, const SrSimulatedViewer* pViewer);

/**
 * @brief Upper bound on the rectangles @ref srWeaverSetComposeLayerDirtyRects
 *        treats one by one; more are replaced by their bounding box.
 */
#define SR_COMPOSE_MAX_DIRTY_RECTS 64

/**
 * @brief Tells the weaver which areas of this frame's 2D compose layer
 *        changed since the previous submitted layer, so it may re-filter
 *        only those.
 *
 * The finer form of @ref srWeaverSetComposeLayerUnchanged.  A page that
 * changes in small areas (typing, a blinking caret, hover, a small
 * animation) otherwise has its whole layer filtered for the lens on every
 * frame.  With the changed areas named, the Direct3D 11 weaver re-filters
 * each of them grown by its filter's reach (one lens period across plus the
 * slant over one colour cycle, one colour cycle down, plus a pixel) and
 * keeps its filtered layer everywhere else.  The result is the same as
 * filtering the whole layer, to within float rounding.  The reuse
 * conditions of @ref srWeaverSetComposeLayerUnchanged apply, backend
 * differences included, and every frame since the last whole-layer
 * filtering must have declared unchanged or dirty rectangles; otherwise
 * the whole layer is filtered, which is always correct.  OpenGL and Vulkan
 * accept the call but re-filter the whole layer on a frame with dirty
 * rectangles; for them it only keeps motion mode (see
 * @ref srWeaverSetComposeLayerUnchanged) from counting a small change as a
 * changed frame.
 *
 * Outside @p pRects the layer must have the same pixels as the previous
 * submitted layer, whichever texture holds them (a ring of textures is
 * fine).  Rectangles are in layer pixels from the layer's top-left corner,
 * @c left / @c top inclusive and @c right / @c bottom exclusive.  They are
 * clamped to the layer; empty and inverted ones are ignored; when more than
 * @ref SR_COMPOSE_MAX_DIRTY_RECTS remain, their bounding box is used.  They
 * may overlap.
 *
 * @par Zone map contract
 * With a zone map (see @ref srWeaverSetComposeInputsDX11), the weaver skips
 * the filter where the lens is off (zone 0 over the filter's whole reach)
 * and keeps its filtered layer outside the rectangles regardless of the
 * zone map.  So on a frame where the zone map changes, the caller must
 * include the changed area in @p pRects, or not call this function (or
 * pass @c SR_FALSE to @ref srWeaverSetComposeLayerUnchanged): the whole
 * layer is then treated as changed.
 *
 * - @p count 0 means the layer is unchanged: exactly
 *   @ref srWeaverSetComposeLayerUnchanged with @c SR_TRUE.
 * - Not calling it (and not calling
 *   @ref srWeaverSetComposeLayerUnchanged) means the whole layer changed,
 *   the default.
 * - If both functions are called for one frame, the last call wins.
 * - Like @ref srWeaverSetComposeLayerUnchanged, using it enables motion
 *   mode.  A frame whose rectangles cover more than a quarter of the layer
 *   counts as changed there (after three such frames in a row the layer is
 *   filtered on a coarser grid, and the rectangles are not used); a frame
 *   with less does not.
 *
 * This frame only: cleared at the end of the next @ref srWeaverWeave.
 * Calling it without a layer, or with compose off, is accepted and has no
 * effect.  The rectangles are copied; @p pRects need not outlive the call.
 *
 * @param weaver  A valid weaver handle.
 * @param pRects  @p count rectangles; may be @c NULL only when @p count is 0.
 * @param count   Number of rectangles; 0 = the layer is unchanged.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pRects is @c NULL and
 *         @p count is not 0; nothing is set then.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED when this weaver's backend
 *         cannot compose (Direct3D 11, OpenGL and Vulkan can in this version).
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function: fall back to
 *         @ref srWeaverSetComposeLayerUnchanged (@c SR_TRUE when nothing
 *         changed, otherwise nothing), which that runtime may also lack;
 *         either way the result is correct.
 *
 * @note Call on the thread that calls @ref srWeaverWeave.
 *
 * @see srWeaverSetComposeLayerUnchanged, srWeaverSetComposeInputsDX11
 */
SrResult SR_CALL srWeaverSetComposeLayerDirtyRects(SrWeaver weaver, const SrRecti* pRects, uint32_t count);

/**
 * @brief How the values in a surface the weaver samples or writes are encoded.
 */
typedef enum SrColorEncoding {
    /** Decided from the surface's format, as the weaver does without this call (ST-5863):
     *  8-bit UNORM is sRGB-encoded, *_SRGB views are decoded by the hardware, float is linear. */
    SR_COLOR_ENCODING_AUTO     = 0,
    /** sRGB-encoded (IEC 61966-2-1), whatever the format says. */
    SR_COLOR_ENCODING_SRGB     = 1,
    /** Linear light, whatever the format says (e.g. linear values in 8-bit UNORM). */
    SR_COLOR_ENCODING_LINEAR   = 2,
    /** SMPTE ST 2084 (PQ), as in HDR10. Decoded with SDR reference white
     *  (203 cd/m², ITU-R BT.2408) at linear 1.0, so the anti-crosstalk tuning holds. */
    SR_COLOR_ENCODING_PQ       = 3,
    SR_COLOR_ENCODING_MAX_ENUM = 0x7FFFFFFF
} SrColorEncoding;

/**
 * @brief Declare how the weaver's input views and its render target are encoded (ST-5875).
 *
 * The weave and its anti-crosstalk add and subtract light, so they run in linear light.
 * For 8-bit, *_SRGB and float surfaces the weaver works out the decode and encode from
 * the formats; a 10-bit surface (e.g. @c DXGI_FORMAT_R10G10B10A2_UNORM) may hold PQ
 * (HDR10) or SDR, which no format tells apart, so HDR10 content is only woven in linear
 * light when the caller says so here.
 *
 * @c SR_COLOR_ENCODING_AUTO on both sides returns to the format-derived behaviour.
 * @c SR_COLOR_ENCODING_AUTO on one side only follows that side's format, except on a
 * surface whose transfer function cannot be told from its format (a 10-bit UNORM such as
 * @c DXGI_FORMAT_R10G10B10A2_UNORM): there it follows the other side, so @c SRGB with
 * @c AUTO on a 10-bit target weaves as sRGB on both sides, and @c PQ with @c AUTO on a
 * 10-bit target as PQ on both. Declare both sides when they differ.
 * An explicit @ref srWeaverSetShaderSRGBConversion still decides a side declared
 * @c AUTO here.
 *
 * Primaries are passed through untouched: BT.2020 content is woven in BT.2020, with no
 * gamut conversion. Applications that never call this function weave exactly as before;
 * their shaders are not changed by it.
 *
 * @param weaver  A valid weaver handle.
 * @param input   Encoding of the views the weaver samples.
 * @param output  Encoding the weaver writes to its render target.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE for a value outside @ref SrColorEncoding;
 *         nothing is set then.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED when this weaver's backend cannot honour
 *         the request (Direct3D 11 can in this version).
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime predates this
 *         function.
 *
 * @see srWeaverSetShaderSRGBConversion
 */
SrResult SR_CALL srWeaverSetColorEncoding(SrWeaver weaver, SrColorEncoding input, SrColorEncoding output);

/* ------------------------------------------------------------------ */
/* Eye-tracking policy and state                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Defined when this header declares @ref srWeaverSetTrackingPolicy,
 *        @ref srWeaverGetTrackingState, @ref SrTrackingPolicy and @ref SrTrackingState.
 *
 * For compile-time detection (@c \#ifdef). It says nothing about the installed runtime:
 * an older one answers both functions with @ref SR_ERROR_FUNCTION_UNSUPPORTED.
 */
#define SR_WEAVER_TRACKING_POLICY_AVAILABLE 1

/**
 * @brief What one weaver asks of its SR context's eye tracking.
 *
 * A v2 weaver's eye tracking rests (the tracker camera may pause and its LED go off) once
 * the context's lens preference has been off for @c [Weaver] @c tracking_rest_after_2d_s
 * (default 20 s, per device in @c sr_config.ini), and wakes the moment the lens preference
 * is on again. This enum lets a weaver override that for its own part.
 *
 * With several weavers in one context, the context rests only when nothing needs tracking:
 * - any weaver with @c SR_TRACKING_POLICY_ALWAYS_ON keeps it awake, whatever the others ask;
 * - a weaver with @c SR_TRACKING_POLICY_OFF withdraws only its own demand: an
 *   @c SR_TRACKING_POLICY_AUTO weaver in 3D still keeps the context tracking;
 * - a live @ref SrEyeTracker (either mode) keeps the context awake under every policy.
 */
typedef enum SrTrackingPolicy {
    /** The rest gate decides: rest once the lens preference has been off for the hold. The
     *  default; a weaver that never calls @ref srWeaverSetTrackingPolicy behaves so. */
    SR_TRACKING_POLICY_AUTO      = 0,
    /** Never let the context rest while this weaver lives, e.g. a calibration tool that needs
     *  the viewer's eyes while it shows 2D. */
    SR_TRACKING_POLICY_ALWAYS_ON = 1,
    /** This weaver needs no tracking, whatever the lens: as if its hold had elapsed, now.
     *  For an application that knows it shows 2D for a long time. */
    SR_TRACKING_POLICY_OFF       = 2,
    SR_TRACKING_POLICY_MAX_ENUM  = 0x7FFFFFFF
} SrTrackingPolicy;

/**
 * @brief Whether the eyes a weaver reports follow a viewer.
 */
typedef enum SrTrackingState {
    /** A viewer is tracked for this weaver: its newest eye sample is no older than the
     *  face-lost delay (3 s; the delay after which the eyes start easing to the 2D target
     *  when the face is lost). A viewer outside the
     *  viewing zone still counts: samples keep coming while the eyes ease to the 2D target.
     *  Also reported while a simulated viewer is set (@ref srWeaverSetSimulatedViewer). */
    SR_TRACKING_STATE_TRACKING = 0,
    /** Tracking runs but follows no viewer: no sample yet, or none for longer than the
     *  face-lost delay, so the eyes ease to, or are at, the 2D target. Also a bound weaver
     *  whose device has no eye tracker. This and @c SR_TRACKING_STATE_TRACKING describe
     *  @ref SR_TRACKING_LOSS_MODE_MANAGED; @ref srWeaverSetTrackingLossMode gives the
     *  manual mode's rules. */
    SR_TRACKING_STATE_LOST     = 1,
    /** This weaver's context rests (the lens hold, or @ref SR_TRACKING_POLICY_OFF with nothing
     *  else needing tracking): no samples arrive, and the eyes are the 2D fallback, easing to
     *  the 2D target and then on it. */
    SR_TRACKING_STATE_RESTED   = 2,
    /** Only for a weaver in @ref SR_TRACKING_LOSS_MODE_MANUAL: the viewer is tracked but
     *  outside the viewing zone. Reported from the first sample outside it; the eyes are the
     *  tracked ones, unmodified. A weaver in @ref SR_TRACKING_LOSS_MODE_MANAGED never sees
     *  this value (it reports @c SR_TRACKING_STATE_TRACKING there, as before). */
    SR_TRACKING_STATE_OUT_OF_ZONE = 3,
    SR_TRACKING_STATE_MAX_ENUM = 0x7FFFFFFF
} SrTrackingState;

/**
 * @brief Set this weaver's eye-tracking policy (@ref SrTrackingPolicy).
 *
 * Returns without waiting, so it is safe on a render thread; the SR runtime's own thread
 * applies it within milliseconds, without waiting for the hold: @c SR_TRACKING_POLICY_OFF
 * rests the context when nothing else needs tracking, and @c SR_TRACKING_POLICY_ALWAYS_ON
 * wakes a rested context. Read @ref srWeaverGetTrackingState to see the result. Lens writes
 * keep being recorded under every policy, so back on @c SR_TRACKING_POLICY_AUTO a lens
 * preference already off for longer than the hold rests then too, and one that is on keeps
 * tracking.
 *
 * Per weaver, not persisted; it ends with the weaver. It works whether or not the rest gate
 * is enabled on the device: with @c tracking_rest_after_2d_s = @c off, @c OFF still rests and
 * @c AUTO never does. Every v2 backend supports it (Direct3D 11 and 12, OpenGL, Vulkan; Metal:
 * not yet verified).
 *
 * @param weaver  A valid weaver handle.
 * @param policy  One of @ref SrTrackingPolicy.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE for a value outside @ref SrTrackingPolicy;
 *         nothing changes then.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if this weaver's backend does not support it.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime predates this
 *         function.
 *
 * @see srWeaverGetTrackingState
 */
SrResult SR_CALL srWeaverSetTrackingPolicy(SrWeaver weaver, SrTrackingPolicy policy);

/**
 * @brief Whether the eyes this weaver reports follow a viewer (@ref SrTrackingState).
 *
 * Cheap and safe to call every frame from the render thread, before or after
 * @ref srWeaverGetPredictedEyePositions: it takes only the locks predicting the eyes takes
 * and allocates nothing.
 *
 * With presence (a DisplayXR-style host): treat @c SR_TRACKING_STATE_RESTED as "no viewer"
 * ahead of the machine-wide presence events (@c UserFound / @c UserLost,
 * @c DisplayUserPresence). Presence describes the camera, which another process may keep
 * streaming while this context rests, so it can stay "found" while this weaver's eyes are
 * the 2D fallback. When the state is not @c RESTED, presence and @c TRACKING / @c LOST both
 * apply; @c LOST is per weaver and lags a real loss by the face-lost delay, as the eyes do.
 * The inter-eye distance of the predicted eyes falls below 1 mm only once the ease to the
 * target is done (about 1.5 s after @c RESTED begins).
 *
 * Probing the installed runtime before any weaver exists (e.g. to decide, before
 * @ref srInitialize, whether a host still needs its own @ref SrEyeTracker): after
 * @ref srCreateInstance, call it with a @c NULL weaver. @ref SR_ERROR_HANDLE_INVALID means
 * the runtime has this function and @ref srWeaverSetTrackingPolicy;
 * @ref SR_ERROR_FUNCTION_UNSUPPORTED means it predates them. Before @ref srCreateInstance
 * the answer is always @ref SR_ERROR_FUNCTION_UNSUPPORTED (no runtime is loaded yet).
 *
 * @param weaver  A valid weaver handle.
 * @param pState  Receives the state. Untouched on failure.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pState is @c NULL.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if this weaver's backend does not support it.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime predates this
 *         function.
 *
 * @see srWeaverSetTrackingPolicy, srWeaverGetPredictedEyePositions
 */
SrResult SR_CALL srWeaverGetTrackingState(SrWeaver weaver, SrTrackingState* pState);

/**
 * @brief Defined when this header declares @ref srWeaverSetTrackingLossMode,
 *        @ref srWeaverGetTrackingLossMode, @ref SrTrackingLossMode and
 *        @ref SR_TRACKING_STATE_OUT_OF_ZONE.
 *
 * For compile-time detection (@c \#ifdef). It says nothing about the installed runtime:
 * an older one answers both functions with @ref SR_ERROR_FUNCTION_UNSUPPORTED.
 */
#define SR_WEAVER_TRACKING_LOSS_MODE_AVAILABLE 1

/**
 * @brief Who handles a lost or out-of-zone viewer for one weaver: the SR runtime or the
 *        application.
 *
 * Per weaver: two weavers in one context may use different modes without affecting each
 * other's eyes or state. It applies to both of the weaver's predictions, the eyes it weaves
 * for and the eyes @ref srWeaverGetPredictedEyePositions reports. Smoothing and prediction
 * are the same in both modes; only what happens around a loss differs.
 */
typedef enum SrTrackingLossMode {
    /** The runtime hides the loss, as every weaver did before this enum: after the face-lost
     *  delay (3 s) the eyes ease to the 2D target, outside the viewing zone they start easing to
     *  it at once, on recovery they ease back over about 1 s, and while they are collapsed the
     *  weaver may show the left view (@c show_left_view_when_not_tracking). The default; a weaver
     *  that never calls @ref srWeaverSetTrackingLossMode behaves so. */
    SR_TRACKING_LOSS_MODE_MANAGED = 0,
    /** The application handles the loss, e.g. an OpenXR runtime serving
     *  @c XR_EYE_TRACKING_MODE_MANUAL_DXR. The runtime never eases:
     *  - on loss the eyes hold the last tracked pair; on recovery they snap to the tracked
     *    pair;
     *  - outside the viewing zone they are the tracked eyes, unmodified;
     *  - before the first tracked pair they are the nominal viewpoint (the 2D target);
     *  - the weaver keeps weaving with those eyes: it never falls back to the left view.
     *  @ref srWeaverGetTrackingState then also reports @ref SR_TRACKING_STATE_OUT_OF_ZONE,
     *  and its @c LOST no longer waits for the face-lost delay (see
     *  @ref srWeaverSetTrackingLossMode). */
    SR_TRACKING_LOSS_MODE_MANUAL  = 1,
    SR_TRACKING_LOSS_MODE_MAX_ENUM = 0x7FFFFFFF
} SrTrackingLossMode;

/**
 * @brief Set this weaver's tracking-loss mode (@ref SrTrackingLossMode).
 *
 * Takes effect from the next prediction; safe on a render thread. Per weaver, not
 * persisted; it ends with the weaver.
 *
 * In @ref SR_TRACKING_LOSS_MODE_MANUAL, @ref srWeaverGetTrackingState reports:
 * - @ref SR_TRACKING_STATE_LOST from the tracker's per-frame face detection (debounced over
 *   about 3 camera frames, so a blink is not a loss) when the tracker publishes it;
 *   otherwise once the newest eye sample's capture time is more than 250 ms old;
 * - @ref SR_TRACKING_STATE_OUT_OF_ZONE immediately, from the first sample outside the
 *   viewing zone (the zone the managed ease uses; a few millimetres of hysteresis keep a
 *   viewer on the border from flapping);
 * - @ref SR_TRACKING_STATE_TRACKING again on the first fresh sample back inside the zone past
 *   the hysteresis margin (3 mm inside the border), with no delay;
 * - @ref SR_TRACKING_STATE_RESTED exactly as in @ref SR_TRACKING_LOSS_MODE_MANAGED; the eyes
 *   hold meanwhile.
 * In @ref SR_TRACKING_LOSS_MODE_MANAGED nothing changes.
 *
 * Supported by every v2 backend: Direct3D 9, 10, 11 and 12, OpenGL, Vulkan and Metal.
 *
 * @param weaver  A valid weaver handle.
 * @param mode    One of @ref SrTrackingLossMode.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid. Called with a @c NULL
 *         weaver after @ref srCreateInstance, this is also the probe:
 *         @ref SR_ERROR_HANDLE_INVALID means the runtime has this function,
 *         @ref SR_ERROR_FUNCTION_UNSUPPORTED that it predates it.
 * @return @ref SR_ERROR_VALIDATION_FAILURE for a value outside @ref SrTrackingLossMode;
 *         nothing changes then.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if this weaver's backend does not support it.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime predates this
 *         function.
 *
 * @see srWeaverGetTrackingLossMode, srWeaverGetTrackingState
 */
SrResult SR_CALL srWeaverSetTrackingLossMode(SrWeaver weaver, SrTrackingLossMode mode);

/**
 * @brief This weaver's tracking-loss mode (@ref SrTrackingLossMode).
 *
 * @param weaver  A valid weaver handle.
 * @param pMode   Receives the mode. Untouched on failure.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid (the @c NULL-weaver probe
 *         of @ref srWeaverSetTrackingLossMode applies here too).
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pMode is @c NULL.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if this weaver's backend does not support it.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime predates this
 *         function.
 *
 * @see srWeaverSetTrackingLossMode
 */
SrResult SR_CALL srWeaverGetTrackingLossMode(SrWeaver weaver, SrTrackingLossMode* pMode);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_weaver */

#endif /* SR_WEAVER_H */
