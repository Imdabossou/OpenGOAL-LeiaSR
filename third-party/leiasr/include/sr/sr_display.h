/**
 * @file sr_display.h
 * @brief SR display discovery and property queries.
 *
 * An @ref SrDisplay represents an SR-enabled monitor (a Leia lightfield
 * display). Displays are created from an @ref SrInstance and provide
 * read-only access to the physical properties of the attached panel.
 *
 * @section sr_display_readiness Readiness: when the answers are real
 *
 * Creating a display never waits for one. Until the SR Service has
 * identified the panel -- the service is still starting, or the panel is
 * asleep so its serial link is down -- @ref srCreateDisplay succeeds and the
 * handle is bound to a *default display*: a placeholder with no product
 * code. In that state @ref srDisplayIsValid reports @ref SR_FALSE,
 * @ref srDisplayGetLocation returns an empty rectangle, and the remaining
 * geometry getters return @ref SR_SUCCESS with **placeholder values** (a
 * generic product's resolution, physical size, dot pitch, recommended
 * texture size and viewing position), not @ref SR_ERROR_DISPLAY_NOT_FOUND.
 * An application that reads them once at startup and trusts them is
 * configured for a panel it does not have.
 *
 * A display is *ready* when both hold:
 *   1. @ref srDisplayIsValid reports @ref SR_TRUE (a product code is known), and
 *   2. @ref srDisplayGetLocation returns a non-empty rectangle (the desktop shows it).
 *
 * A handle created before the panel was identified converges on its own:
 * while it is bound to the default display every getter re-asks the runtime
 * for the primary SR display, so re-checking the two conditions above on the
 * *same* handle is the whole readiness protocol; there is no need to destroy
 * and re-create it. Poll them, or on Windows block instead of polling:
 * `Global\sharedDeviceSerialEvent` is a manual-reset event the SR Service
 * keeps **set while at least one SR display is identified and reset while
 * none is**. Open it with
 * `OpenEventA(SYNCHRONIZE, FALSE, "Global\\sharedDeviceSerialEvent")` (its
 * security descriptor grants this to every authenticated user, no elevation
 * needed), wait on it, then re-check the two conditions. If it does not
 * exist yet the service has not started: poll until it does. Waking is a
 * hint, not a verdict; always re-check.
 *
 * A handle created without @ref SrDisplayBindingInfo keeps its panel once
 * ready, also when the service makes another panel active. It moves only
 * when its own panel's device leaves while another identified SR panel stays
 * (two panels, one unplugged): the next call on the same handle reports the
 * service's active panel, its identifier included. While no panel is
 * identified, or the service cannot be reached, it keeps reporting the last
 * one, as it always has on a one-panel machine. A bound handle never moves;
 * see @ref sr_display_binding.
 *
 * @section sr_units Units: every geometry here is in device pixels
 *
 * Every pixel geometry this SDK reports or accepts -- @ref srDisplayGetLocation,
 * @ref srDisplayGetResolution, @ref srDisplayGetPhysicalResolution,
 * @ref srWeaverSetPresentOrigin, @ref srWeaverSnapToPhase -- is in **device
 * pixels**: the panel's own addressable pixels, the units the lens geometry is
 * calibrated in. Converting from any logical, scaled or DPI-virtualized
 * coordinate space is the caller's responsibility, and it must be done before
 * the value reaches this SDK.
 *
 * Two of these are not desktop geometry at all. @ref srDisplayGetResolution and
 * @ref srDisplayGetPhysicalResolution are fixed properties of the product, read
 * from its configuration: they are counted in the panel's own pixels, in the
 * panel's unrotated frame, and they do not follow the desktop's display mode,
 * orientation or scale. Only @ref srDisplayGetLocation describes the display as
 * the desktop currently has it. See @ref srDisplayGetResolution.
 *
 * This is not pedantry about units. A wrong *origin* is harmless to the phase
 * search, because only the displacement between two positions enters it and any
 * constant common to both cancels. A wrong *scale* does not cancel: it snaps
 * onto a lattice that is not the panel's, and the result looks plausible rather
 * than broken. So a caller that passes logical pixels sees a working-looking
 * weave that is subtly and permanently wrong.
 *
 * The trap is live on ordinary Windows desktops, because Windows virtualizes
 * screen coordinates for any process that is not per-monitor DPI aware. A
 * DPI-unaware process is told window and monitor geometry in logical pixels --
 * at 150% scaling a 3840x2160 panel is reported as 2560x1440 -- and a
 * system-DPI-aware process gets the same treatment on every monitor whose scale
 * differs from the one it started with, so it can look right on one display and
 * be wrong on the SR display beside it. Neither is a bug in Windows; both are
 * simply not device pixels. An SR application should therefore declare
 * per-monitor (v2) DPI awareness, in which the window and monitor APIs report
 * device pixels, and convert anything that arrives in logical units first.
 *
 * What the SDK reports does not depend on the caller's awareness. On Windows
 * the SDK reads monitor and window geometry under a per-monitor (v2) DPI
 * awareness context of its own, scoped to the query, and restores the calling
 * thread's context afterwards, so @ref srDisplayGetLocation returns device
 * pixels on every call, from a DPI-unaware thread as much as from an aware one.
 * The awareness matters for what the application passes in: an origin it
 * computes from its own window APIs is only device pixels if those APIs were
 * asked from a per-monitor aware thread.
 *
 * The SDK deliberately does not offer a scale query. Scale is a property of the
 * desktop configuration rather than of the display, and on Windows the answer
 * depends on the DPI awareness of the thread asking, so a single getter would
 * be ambiguous: the scale the SDK saw and the scale the caller's window APIs
 * apply need not be the same number. The authoritative source is the one the
 * caller already has, the DPI of its own window or monitor.
 *
 * The same trap exists on Linux. Under a scaled Wayland session an X11
 * client is told its geometry in logical pixels multiplied by XWayland's global
 * scale, which is not the device resolution: on one test machine a physically
 * 2880x1800 laptop panel is reported as 3456x2160, while the 3840x2160 external
 * panel beside it reports correctly only because its scale factor happens to
 * make the two agree. Compositor-side geometry sources are worse, since they
 * usually report logical coordinates directly -- half the device value at scale
 * 2.0. There the SDK enumerates panels over DRM/KMS, which has no notion of
 * logical coordinates at all; a scale query would mean asking the compositor,
 * which the caller is already talking to, and would be ambiguous wherever two
 * scales are live at once, as they are under XWayland -- an integer global
 * scale alongside the compositor's fractional per-output value.
 *
 * On macOS the same rule, spelled out so that the three platforms agree:
 * every rectangle this SDK reports -- @ref srDisplayGetLocation,
 * @ref SrDisplayDescriptor::location, @ref SrMonitorDescriptor's x / y / width /
 * height -- is in **backing pixels** (the panel's device pixels, what
 * @c CGDisplayModeGetPixelWidth counts), with its origin in the **global desktop,
 * top-left corner, y down**, the frame Windows' device-pixel desktop and Linux's
 * DRM/XRandR device-pixel layout use. @c CGDisplayBounds and @c NSScreen.frame
 * answer in **points** with a bottom-left origin; the runtime's Quartz source
 * converts (bounds times the mode's pixel width over its point width, y
 * flipped), so a caller that places an @c NSWindow must convert back with its
 * screen's @c backingScaleFactor. The native mode (@c nativeWidth /
 * @c nativeHeight) is in pixels as well. The SDK does not report the backing
 * scale itself, for the reason given above and because the descriptor layouts
 * are shared with the other lines: derive it as @c nativeWidth / the width of
 * @c CGDisplayBounds(id) in points for the same @c platformHandle (2.0 on a
 * Retina panel at its default mode, 1.0 on an external 4K panel at 1:1).
 *
 * @copyright Copyright (c) Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_display Display
 * @ingroup sr_c_api
 * @brief SR display discovery and property queries.
 * @{
 */

#ifndef SR_DISPLAY_H
#define SR_DISPLAY_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Structures                                                          */
/* ------------------------------------------------------------------ */

/**
 * @struct SrDisplayCreateInfo
 * @brief Parameters for creating an SR display object.
 *
 * Pass a pointer to this structure to @ref srCreateDisplay.  In C++ the
 * @c sType field defaults to @ref SR_TYPE_DISPLAY_CREATE_INFO via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, e.g.
 * @code SrDisplayCreateInfo ci = SrDisplayCreateInfo(.window = hwnd); @endcode
 */
typedef struct SrDisplayCreateInfo {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_DISPLAY_CREATE_INFO. */
    SrStructureType       sType  = SR_TYPE_DISPLAY_CREATE_INFO;
    /** @brief Pointer to an extension structure, or @c NULL. */
    const void*           pNext  = nullptr;
    /**
     * @brief Optional native window handle to bind to a specific display.
     *
     * If non-zero the SDK determines the SR display that contains the
     * given window.  If zero (or @c NULL on pointer platforms) the SDK
     * automatically selects the primary SR display.
     */
    SrNativeWindowHandle  window = 0;
#else
    SrStructureType       sType;
    const void*           pNext;
    SrNativeWindowHandle  window;
#endif
} SrDisplayCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrDisplayCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrDisplayCreateInfo with @c sType pre-filled and the
 *        remaining fields zero-defaulted.  Caller-supplied designated
 *        initializers override the defaults.
 *
 * Only defined when compiling as C; in C++ the member defaults on the
 * struct serve the same role.
 */
#define SrDisplayCreateInfo(...)               \
    (SrDisplayCreateInfo){                     \
        .sType  = SR_TYPE_DISPLAY_CREATE_INFO, \
        .pNext  = NULL,                        \
        .window = 0,                           \
        __VA_ARGS__                            \
    }
#endif

/**
 * @struct SrEffectiveViews
 * @brief Effective view count per colour, filled by
 *        @ref srDisplayGetEffectiveViews.
 *
 * Each value is the number of panel pixels one eye spends per sample of
 * that colour; @c sqrt() of a value is the linear resolution factor for
 * that colour.  @c viewCount is the number of addressable views within
 * the view cone (subpixels per lens pitch); the per-colour values are the
 * pixels per sample actually delivered, which equals @c viewCount only
 * when the colour cycle and the sampling bound coincide.  In C++ the @c sType field defaults to
 * @ref SR_TYPE_EFFECTIVE_VIEWS via in-class member initialization; in C
 * use the like-named function-style macro.
 */
typedef struct SrEffectiveViews {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_EFFECTIVE_VIEWS. */
    SrStructureType sType  = SR_TYPE_EFFECTIVE_VIEWS;
    /** @brief Pointer to an extension structure, or @c NULL. */
    void*           pNext  = nullptr;
    /** @brief Panel pixels one eye spends per red sample. */
    float           viewsR = 0.0f;
    /** @brief Panel pixels one eye spends per green sample. */
    float           viewsG = 0.0f;
    /** @brief Panel pixels one eye spends per blue sample. */
    float           viewsB = 0.0f;
    /**
     * @brief Addressable views within the view cone (subpixels per lens
     *        pitch); the per-colour values above are the pixels per sample
     *        actually delivered, which equals viewCount only when the colour
     *        cycle and the sampling bound coincide.
     */
    float           viewCount = 0.0f;
#else
    SrStructureType sType;
    void*           pNext;
    float           viewsR;   /* panel pixels one eye spends per sample of that colour */
    float           viewsG;   /* sqrt() of a value = the linear resolution factor for that colour */
    float           viewsB;
    float           viewCount; /* addressable views within the view cone (subpixels per lens pitch) */
#endif
} SrEffectiveViews;

#if !defined(__cplusplus)
/**
 * @def SrEffectiveViews
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrEffectiveViews with @c sType pre-filled and the remaining
 *        fields zero-defaulted.  C-only.
 */
#define SrEffectiveViews(...)               \
    (SrEffectiveViews){                     \
        .sType  = SR_TYPE_EFFECTIVE_VIEWS,  \
        .pNext  = NULL,                     \
        .viewsR = 0.0f,                     \
        .viewsG = 0.0f,                     \
        .viewsB = 0.0f,                             .viewCount = 0.0f,                  \
        __VA_ARGS__                         \
    }
#endif

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a display object associated with an SR instance.
 *
 * Succeeds whether or not an SR display has been identified yet. If none
 * has, the handle is bound to a placeholder and its getters answer with
 * placeholder values until the panel is identified; see
 * @ref sr_display_readiness for how to tell, and note that the same handle
 * converges once the panel is known, so create it once and re-check it.
 *
 * @param[in]  instance     A valid, initialised @ref SrInstance.
 * @param[in]  pCreateInfo  Pointer to a valid @ref SrDisplayCreateInfo.
 *                          Must not be @c NULL.
 * @param[out] pDisplay     On success, receives the new display handle.
 *                          Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any required parameter is
 *         @c NULL or invalid.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_OUT_OF_MEMORY if allocation fails.
 *
 * @see srDestroyDisplay
 */
SrResult SR_CALL srCreateDisplay(SrInstance                  instance,
                                 const SrDisplayCreateInfo*  pCreateInfo,
                                 SrDisplay*                  pDisplay);

/**
 * @brief Destroy a display object and release its resources.
 *
 * After this call the @p display handle is invalid and must not be
 * used again.
 *
 * @param[in] display  The display to destroy.  May be @c NULL, in
 *                     which case the call is a no-op.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid
 *         handle.
 *
 * @see srCreateDisplay
 */
SrResult SR_CALL srDestroyDisplay(SrDisplay display);

/**
 * @brief Get the input resolution the display product is specified for.
 *
 * This is a fixed property of the product, read from its screen
 * configuration (@c screen.ini, @c resolutionWidth / @c resolutionHeight),
 * not a query of the desktop. It is the resolution the panel accepts at its
 * native mode, in the panel's unrotated (landscape) frame. For most products
 * it equals @ref srDisplayGetPhysicalResolution; the two differ only where the
 * product's accepted input resolution is not its physical pixel count.
 *
 * It does not follow the desktop:
 * - it is not swapped when the display is rotated: a 3840x2160 panel rotated
 *   to portrait still reports 3840x2160 here, while @ref srDisplayGetLocation
 *   reports a 2160x3840 rectangle;
 * - it does not change when the desktop runs the display at a non-native mode
 *   or at a scale other than 100%.
 *
 * For the display's current extent on the desktop -- the current mode, in
 * device pixels, with the rotation applied, which is the frame
 * @ref srWeaverSetPresentOrigin and @ref srWeaverSnapToPhase use -- call
 * @ref srDisplayGetLocation, not this function. Do not mix the two: a size
 * from here combined with a position from @ref srDisplayGetLocation is wrong
 * on a rotated display and on a non-native mode.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pWidth   Receives the width in pixels.  Must not be @c NULL.
 * @param[out] pHeight  Receives the height in pixels.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any output pointer is @c NULL.
 */
SrResult SR_CALL srDisplayGetResolution(SrDisplay display,
                                        int32_t*  pWidth,
                                        int32_t*  pHeight);

/**
 * @brief Get the native physical resolution of the display panel.
 *
 * This is the raw pixel count of the panel hardware, independent of
 * any desktop scaling.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pWidth   Receives the physical width in pixels.  Must not be @c NULL.
 * @param[out] pHeight  Receives the physical height in pixels.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any output pointer is @c NULL.
 */
SrResult SR_CALL srDisplayGetPhysicalResolution(SrDisplay display,
                                                int32_t*  pWidth,
                                                int32_t*  pHeight);

/**
 * @brief Get the physical dimensions of the display panel.
 *
 * @param[in]  display    A valid display handle.
 * @param[out] pWidthCm   Receives the width of the active area in centimetres.
 *                         Must not be @c NULL.
 * @param[out] pHeightCm  Receives the height of the active area in centimetres.
 *                         Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any output pointer is @c NULL.
 */
SrResult SR_CALL srDisplayGetPhysicalSize(SrDisplay display,
                                          float*    pWidthCm,
                                          float*    pHeightCm);

/**
 * @brief Get the dot pitch of the display panel.
 *
 * Dot pitch is the centre-to-centre distance between adjacent
 * sub-pixels, expressed in centimetres.
 *
 * @param[in]  display     A valid display handle.
 * @param[out] pDotPitchCm Receives the dot pitch in centimetres.
 *                          Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pDotPitchCm is @c NULL.
 */
SrResult SR_CALL srDisplayGetDotPitch(SrDisplay display,
                                      float*    pDotPitchCm);

/**
 * @brief Get the display location as an axis-aligned rectangle.
 *
 * Returns the position and extent of the display in the virtual
 * desktop coordinate system, in device pixels (see @ref sr_units). On
 * Windows the result is the same whatever the DPI awareness of the calling
 * thread: it is what a per-monitor (v2) aware thread would read.
 *
 * The rectangle is the display as the desktop currently runs it: the
 * current display mode, with the rotation applied, so a portrait-rotated
 * panel is taller than it is wide. @ref srDisplayGetResolution is a fixed
 * product property and does neither.
 *
 * An empty rectangle (zero width or height) with @ref SR_SUCCESS means the
 * display is not ready: either the panel has not been identified yet
 * (@ref srDisplayIsValid is @ref SR_FALSE) or it is identified but the
 * desktop does not currently show it. A non-empty rectangle together with
 * @ref srDisplayIsValid == @ref SR_TRUE is the readiness condition; see
 * @ref sr_display_readiness.
 *
 * The **extent** is always the panel's device-pixel resolution, and is the part
 * of this answer the SDK will refuse rather than approximate: a wrong size does
 * not cancel out of the weaver's phase search the way a wrong position does.
 *
 * On Windows the **position** is always a desktop-global device-pixel
 * coordinate. Elsewhere it is always a device-pixel offset, but it is a
 * *desktop-global* coordinate only when a device-pixel desktop coordinate space exists and the
 * runtime could verify it. Where it could not, the position is the panel's
 * offset within its own scanout framebuffer -- @c (0,0) under any Wayland
 * compositor -- which means "not reported": treat the rectangle as
 * panel-relative.
 *
 * That caveat is unavoidable rather than an implementation gap. A desktop's
 * coordinate space belongs to the display server, and display servers lay
 * monitors out in *logical* pixels. Where two monitors run at different scale
 * factors there is no consistent device-pixel expression of that layout: a
 * 2880-device-pixel-wide panel that occupies 1728 logical columns places its
 * right-hand neighbour at a different desktop x depending on which unit you
 * measure in, and no component of the system agrees on which one is "the"
 * device-pixel answer. Rather than return a confident wrong number, the SDK
 * declines to answer and says so in the log.
 *
 * A caller that needs to place a window on the SR panel should therefore
 * identify the monitor by physical size or by this rectangle's extent, not by
 * its origin, and take the placement coordinates from the window system it is
 * actually talking to -- which are that window system's units, not these.
 *
 * On Linux the geometry comes from DRM/KMS, whose sizes are scanout modes and
 * so device pixels by construction. The X server's RandR view is used for the
 * desktop position only when every monitor it reports agrees with the scanout
 * mode of the panel it is; under a scaled XWayland session it does not, and the
 * runtime logs one warning naming the monitor that disagreed.
 * * On macOS the rectangle is in backing pixels of the global desktop, origin
 * top-left, y down (see @ref sr_units); it is empty until the Quartz monitor
 * source has placed the panel.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pRect    Receives the display rectangle.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pRect is @c NULL.
 */
SrResult SR_CALL srDisplayGetLocation(SrDisplay display,
                                      SrRecti*  pRect);

/**
 * @brief Get the recommended render-target texture size.
 *
 * Returns the texture dimensions that the SDK recommends for
 * stereoscopic rendering on this display.  Using these dimensions
 * avoids unnecessary scaling and maximises visual quality.
 *
 * The size covers both views side by side: each view is
 * @p *pWidth / 2 by @p *pHeight.  To size views for a window or canvas,
 * use @ref srDisplayGetRecommendedViewScale instead.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pWidth   Receives the recommended width in pixels.
 *                      Must not be @c NULL.
 * @param[out] pHeight  Receives the recommended height in pixels.
 *                      Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any output pointer is @c NULL.
 */
SrResult SR_CALL srDisplayGetRecommendedTextureSize(SrDisplay display,
                                                    int32_t*  pWidth,
                                                    int32_t*  pHeight);

/** Defined when this header declares @ref srDisplayGetRecommendedViewScale, so code built against
 *  several SDK versions can test for it. Whether the installed runtime has it is the call's result. */
#define SR_HAS_DISPLAY_RECOMMENDED_VIEW_SCALE 1

/**
 * @brief Get the recommended per-view render scale.
 *
 * How large to render each view relative to the area it is shown in: a
 * view for a window, canvas or full screen of W x H device pixels on this
 * display should be rendered at (@p *pScaleX x W) by (@p *pScaleY x H).
 * Most SR displays recommend 0.5 x 0.5.  It is the display configuration's
 * recommended view size (the legacy @c getRecommendedViewsTextureWidth()
 * / @c getRecommendedViewsTextureHeight()) divided by the panel resolution,
 * in the display's current orientation.  Unlike
 * @ref srDisplayGetRecommendedTextureSize, it needs no halving and does
 * not depend on how the views are packed into a texture, which is the
 * weaver's business.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pScaleX  Receives the horizontal scale, above 0.  Must not be @c NULL.
 * @param[out] pScaleY  Receives the vertical scale, above 0.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any output pointer is @c NULL.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function: derive the scale from
 *         @ref srDisplayGetRecommendedTextureSize (side-by-side in 1.38 and
 *         later, one view in earlier v2 runtimes) and the panel resolution.
 */
SrResult SR_CALL srDisplayGetRecommendedViewScale(SrDisplay display,
                                                  float*    pScaleX,
                                                  float*    pScaleY);

/**
 * @brief Get the default (design-centre) viewing position.
 *
 * Returns the 3D point at which the display is designed to be viewed,
 * in millimetres relative to the centre of the display panel.  This
 * can be used as a fallback eye position when the tracker is
 * unavailable.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pXMm     Receives the X position in mm.  Must not be @c NULL.
 * @param[out] pYMm     Receives the Y position in mm.  Must not be @c NULL.
 * @param[out] pZMm     Receives the Z position in mm.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no SR display is attached.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if any output pointer is @c NULL.
 */
SrResult SR_CALL srDisplayGetDefaultViewingPosition(SrDisplay display,
                                                    float*    pXMm,
                                                    float*    pYMm,
                                                    float*    pZMm);

/**
 * @brief Check whether a valid SR display is currently connected.
 *
 * @ref SR_TRUE means the handle is bound to an identified SR product
 * (its product code is known, so the geometry the other getters report is
 * the real panel's). @ref SR_FALSE means the handle is still on the
 * placeholder default display and the other getters return placeholder
 * values. This is the first half of the readiness condition, the second
 * being a non-empty @ref srDisplayGetLocation; see
 * @ref sr_display_readiness. A handle that reports @ref SR_FALSE now
 * flips to @ref SR_TRUE once the SR Service identifies the panel: re-ask
 * the same handle, or wait on `Global\sharedDeviceSerialEvent` first.
 * A handle bound with @ref SrDisplayBindingInfo also reports @ref SR_FALSE
 * while its device has left and another is published (@ref sr_display_binding).
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pValid   Receives @ref SR_TRUE if an SR display is
 *                      connected and operational, @ref SR_FALSE
 *                      otherwise.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pValid is @c NULL.
 */
SrResult SR_CALL srDisplayIsValid(SrDisplay display,
                                  SrBool32* pValid);

/**
 * @brief Get the unique identifier of the display.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pId      Receives the display identifier.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pId is @c NULL.
 */
SrResult SR_CALL srDisplayGetIdentifier(SrDisplay display, uint64_t* pId);

/**
 * @brief Get the angular width of the display's viewing cone.
 *
 * The lenticular lens sweeps one full period of views over a horizontal
 * angle, the viewing cone.  A viewer sees a clean stereo pair while both
 * eyes stay inside it, and the weaver keeps the cone centred on the
 * tracked head.  This is the only optical property of the panel an
 * application needs: with @ref srDisplayGetOptimalViewingDistance it says
 * how far away a viewer should sit, and at any distance @c z the
 * comfortable region is @c 2*z*tan(angle/2) wide.
 *
 * @param[in]  display    A valid display handle.
 * @param[out] pAngleDeg  Receives the full cone angle in degrees, rounded
 *                        to 0.1 degree.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pAngleDeg is @c NULL.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no calibrated SR display is
 *         attached; @p *pAngleDeg is then 0.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 */
SrResult SR_CALL srDisplayGetViewConeAngle(SrDisplay display,
                                           float*    pAngleDeg);

/**
 * @brief Get the optimal viewing distance for a viewer.
 *
 * The distance at which the viewer's interpupillary distance (IPD) spans
 * exactly half the viewing cone, so each eye sits in the middle of its
 * own half and the tolerance to head motion is largest:
 *
 *     distance = ipd / tan(angle / 2)
 *
 * Pass the IPD the eye tracker measures (the distance between the two
 * eye positions of an @ref SrEyePair) for a per-viewer answer, or a
 * non-positive value for the 63 mm adult average.  With the average IPD
 * and no per-product override this is the Z of
 * @ref srDisplayGetDefaultViewingPosition.
 *
 * @param[in]  display      A valid display handle.
 * @param[in]  ipdMm        The viewer's interpupillary distance in mm, or
 *                          a value <= 0 for the average.
 * @param[out] pDistanceMm  Receives the distance in whole mm, from the
 *                          rounded cone angle.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pDistanceMm is @c NULL.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no calibrated SR display is
 *         attached; @p *pDistanceMm is then 0.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 */
SrResult SR_CALL srDisplayGetOptimalViewingDistance(SrDisplay display,
                                                    float     ipdMm,
                                                    float*    pDistanceMm);

/**
 * @brief Get the effective view count per colour.
 *
 * For each colour, the number of panel pixels one eye spends per sample
 * of that colour; @c sqrt() of a value is the linear resolution factor
 * for that colour.  It is the larger of the colour-cycle cell (the panel
 * area between repeats of the colour along one lens, which the 2D kernel
 * averages over) and the sampling bound (the area per read of the colour,
 * from its share of the subpixels).  The two coincide only when each
 * cycle cell holds exactly one read of the colour; on a vertical lens
 * there is no colour cycle and the value is the sampling bound.
 *
 * @param[in]     display  A valid display handle.
 * @param[in,out] pViews   @c sType must be @ref SR_TYPE_EFFECTIVE_VIEWS;
 *                         receives the three counts and the view count, each
 *                         to 2 significant figures.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pViews is @c NULL or its
 *         @c sType is wrong.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if no calibrated SR display is
 *         attached; all four counts are then 0.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 */
SrResult SR_CALL srDisplayGetEffectiveViews(SrDisplay         display,
                                            SrEffectiveViews* pViews);

/* ------------------------------------------------------------------ */
/* Display enumeration                                                 */
/* ------------------------------------------------------------------ */
/*
 * @section sr_display_enumeration Which monitors are SR displays
 *
 * @ref srCreateDisplay binds the one SR display the runtime considers active.
 * A display controller that routes windows to monitors itself (see
 * @ref sr_weaver_routing) needs the whole answer instead: which of the
 * connected monitors are SR hardware, with enough identity to tie each one
 * to the controller's own monitor list and to the SR device behind it.
 * @ref srEnumerateDisplays gives exactly that, one @ref SrDisplayDescriptor
 * per SR display. Monitors that are not SR displays are not listed.
 *
 * Two kinds of evidence are reported through @ref SrDisplayConfidence:
 *  - the panel's EDID identity is a known SR product (EDID only);
 *  - additionally, the SR Service has authenticated the device's FPC and it
 *    is this panel (FPC verified): the descriptor then carries the device
 *    serial and its product code. On Windows every authenticated FPC the
 *    service has paired with a monitor is reported this way, not only the
 *    active one. Two panels of the same product with distinct EDID serials
 *    pair unambiguously; without distinct EDID serials they stay EDID only.
 *    A verified display whose device is calibrated can be bound
 *    (@ref sr_display_binding); its handle's @ref srDisplayGetLocation is
 *    the monitor paired with its FPC. The active display's still assumes
 *    its panel is the first monitor of its product code; the descriptor's
 *    location does not.
 *
 * The @c displayId of the display @ref srCreateDisplay binds by default equals
 * what @ref srDisplayGetIdentifier reports for it; on Windows it is listed
 * first, once its panel has been located.
 *
 * Geometry follows @ref sr_units: device pixels throughout. The location's
 * origin is a desktop coordinate only when @c locationIsDesktopGlobal is set;
 * otherwise it is the panel's own scanout offset and only the size is
 * meaningful (@ref srDisplayGetLocation has the same caveat).
 *
 * The set changes when a monitor is plugged, unplugged or reconfigured, and a
 * descriptor's confidence and serial change when the service authenticates or
 * withdraws the device's FPC (a DS1's FPC goes away while its display sleeps).
 * Every call answers from the current state; nothing is cached in the
 * instance. The runtime raises @ref SR_EVENT_TYPE_DISPLAY_TOPOLOGY_CHANGED on
 * every @ref SrSystemMonitor when it notices either; re-enumerate then. Do not cache
 * @c platformHandle across that event: it is a @c CGDirectDisplayID on macOS,
 * which can change across a reconnect or sleep (an HMONITOR or a DRM connector
 * id can too, after a replug). The stable key of a display is its EDID triple
 * (@c edidVendor, @c edidProduct, @c edidSerial) plus @c serial for an
 * FPC-verified one; @c displayId is derived from those and is stable too.
 *
 * Platform status: Windows (q3 line) pairs every authenticated FPC with its
 * monitor; Linux lists the lit DRM/KMS connectors; macOS what the Quartz
 * monitor source reports (every online CGDirectDisplayID). Where the source
 * reports nothing (no WindowServer session, no /dev/dri access) the active SR
 * display is still listed alone (FPC-verified, @c platformHandle 0, location
 * as @ref srDisplayGetLocation).
 *
 * Call pattern (Vulkan style): pass @c NULL for @p pDescriptors to receive
 * the count, then an array of that many descriptors with their @c sType set.
 */

/**
 * @enum SrDisplayConfidence
 * @brief How an enumerated display was recognised as SR hardware.
 */
typedef enum SrDisplayConfidence {
    /** The panel's EDID identity is a known SR product; no FPC confirms it. */
    SR_DISPLAY_CONFIDENCE_EDID_ONLY    = 1,
    /** The SR Service's authenticated FPC names this panel; @c serial is set. */
    SR_DISPLAY_CONFIDENCE_FPC_VERIFIED = 2,
    /** @internal Force 32-bit enum width. */
    SR_DISPLAY_CONFIDENCE_MAX_ENUM     = 0x7FFFFFFF
} SrDisplayConfidence;

/**
 * @struct SrDisplayDescriptor
 * @brief One SR display, as @ref srEnumerateDisplays reports it.
 *
 * In C++ the @c sType field defaults to @ref SR_TYPE_DISPLAY_DESCRIPTOR via
 * in-class member initialization; in C use the like-named function-style
 * macro.  Strings are NUL-terminated and empty when unknown.
 */
typedef struct SrDisplayDescriptor {
#ifdef __cplusplus
    SrStructureType     sType                   = SR_TYPE_DISPLAY_DESCRIPTOR; /**< @ref SR_TYPE_DISPLAY_DESCRIPTOR. */
    void*               pNext                   = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    uint64_t            displayId               = 0;       /**< Stable id; equals @ref srDisplayGetIdentifier for the active display. */
    char                serial[32]              = {};      /**< SR device serial (FPC), when FPC verified. */
    char                productCode[4]          = {};      /**< SR product code, e.g. "D1". */
    SrDisplayConfidence confidence              = SR_DISPLAY_CONFIDENCE_EDID_ONLY; /**< See @ref SrDisplayConfidence. */
    SrRecti             location                = {};      /**< Device (backing) pixels, global desktop, origin top-left, y down; see @c locationIsDesktopGlobal and @ref sr_units. */
    SrBool32            locationIsDesktopGlobal = SR_FALSE;/**< @ref SR_TRUE if the origin is a verified desktop coordinate (always on Windows; on macOS when every active display shares one backing scale, since a 2x panel beside a 1x one has no single backing-pixel desktop; Linux only where RandR proves it). */
    int32_t             nativeWidth             = 0;       /**< Scanout mode width, device pixels (macOS: the mode's pixel width, not points). */
    int32_t             nativeHeight            = 0;       /**< Scanout mode height, device pixels. */
    float               physicalWidthCm         = 0.0f;    /**< EDID image size, 0 when not advertised. */
    float               physicalHeightCm        = 0.0f;    /**< EDID image size, 0 when not advertised. */
    float               refreshHz               = 0.0f;    /**< Current mode's vertical refresh, 0 when unknown. */
    char                edidVendor[4]           = {};      /**< EDID PNP id spelled out, e.g. "ACR", "SAM" (no byte-order question here). */
    uint16_t            edidProduct             = 0;       /**< EDID product id (bytes 10-11 little-endian): the value @c CGDisplayModelNumber / DISPLAYCONFIG's edidProductCodeId report (Odyssey G90XF: 0x785A). */
    uint32_t            edidSerial              = 0;       /**< EDID serial (bytes 12-15 little-endian; @c CGDisplaySerialNumber), 0 when none. */
    char                connector[32]           = {};      /**< Platform connector: DRM "HDMI-A-1" on Linux, device name on Windows, the IOKit port path on macOS. */
    char                outputName[32]          = {};      /**< Display-server output: RandR "HDMI-1" on Linux, when known. */
    uint64_t            platformHandle          = 0;       /**< HMONITOR on Windows, DRM connector id on Linux, CGDirectDisplayID on macOS; 0 when no monitor shows the display. Not stable across reconnect / sleep: re-enumerate on the topology event. */
#else
    SrStructureType     sType;
    void*               pNext;
    uint64_t            displayId;
    char                serial[32];
    char                productCode[4];
    SrDisplayConfidence confidence;
    SrRecti             location;
    SrBool32            locationIsDesktopGlobal;
    int32_t             nativeWidth;
    int32_t             nativeHeight;
    float               physicalWidthCm;
    float               physicalHeightCm;
    float               refreshHz;
    char                edidVendor[4];
    uint16_t            edidProduct;
    uint32_t            edidSerial;
    char                connector[32];
    char                outputName[32];
    uint64_t            platformHandle;
#endif
} SrDisplayDescriptor;

#if !defined(__cplusplus)
/**
 * @def SrDisplayDescriptor
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrDisplayDescriptor with @c sType pre-filled and the remaining
 *        fields zero-defaulted.  C-only.
 */
#define SrDisplayDescriptor(...)                   \
    (SrDisplayDescriptor){                         \
        .sType = SR_TYPE_DISPLAY_DESCRIPTOR,       \
        .pNext = NULL,                             \
        __VA_ARGS__                                \
    }
#endif

/**
 * @brief List the connected monitors that are SR displays.
 *
 * See @ref sr_display_enumeration.
 *
 * @param[in]     instance      A valid instance handle.
 * @param[in,out] pCount        On input, when @p pDescriptors is not @c NULL,
 *                              the array's capacity; on output the number of
 *                              descriptors written (or available, when
 *                              @p pDescriptors is @c NULL).  Must not be
 *                              @c NULL.
 * @param[out]    pDescriptors  @c NULL to query the count, else an array of
 *                              @c *pCount descriptors whose @c sType is
 *                              @ref SR_TYPE_DISPLAY_DESCRIPTOR.
 *
 * @return @ref SR_SUCCESS when every available descriptor was written (or the
 *         count was queried).
 * @return @ref SR_INCOMPLETE when the array was too small; the first
 *         @c *pCount were written.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCount is @c NULL or a
 *         descriptor's @c sType is wrong.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED on a platform where the
 *         runtime cannot enumerate monitors.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 */
SrResult SR_CALL srEnumerateDisplays(SrInstance           instance,
                                     uint32_t*            pCount,
                                     SrDisplayDescriptor* pDescriptors);

/**
 * @brief Get the vertical refresh rate of the display's current mode.
 *
 * @param[in]  display  A valid display handle.
 * @param[out] pHz      Receives the refresh rate in Hz.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p display is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pHz is @c NULL.
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if the display is not connected or
 *         its mode cannot be read; @c *pHz is then 0.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 */
SrResult SR_CALL srDisplayGetRefreshRate(SrDisplay display, float* pHz);

/* ------------------------------------------------------------------ */
/* Monitor enumeration                                                 */
/* ------------------------------------------------------------------ */
/*
 * @section sr_monitor_enumeration Every connected monitor
 *
 * @ref srEnumerateDisplays lists SR displays only. A display controller (the
 * Dashboard, DisplayXR) that places windows on any monitor needs the rest of
 * the desktop too: @ref srEnumerateMonitors lists every active monitor, SR or
 * not, one @ref SrMonitorDescriptor each, and says which are SR panels.
 *
 * The join key is @c platformHandle, the same value @ref SrDisplayDescriptor
 * carries: an SR display's monitor is the one with an equal handle, and that
 * monitor's @c srDisplayId is the display's @c displayId (0 for a monitor
 * that is not an SR display). An SR display that is not part of the desktop
 * (detached, lid closed, the second target of a clone) reports
 * @c platformHandle 0 and has no monitor here. The call creates no SR object;
 * it costs one @ref srEnumerateDisplays plus the OS monitor queries.
 *
 * Geometry is in device pixels, desktop coordinates (@ref sr_units): on macOS
 * backing pixels of the global desktop, origin top-left, y down, never points.
 * Re-enumerate on @ref SR_EVENT_TYPE_DISPLAY_TOPOLOGY_CHANGED and do not cache
 * @c platformHandle across it (a @c CGDirectDisplayID can change across a
 * reconnect or sleep); the stable key of a monitor is its EDID triple.
 *
 * The EDID ids are the platform's own vendor / product numbers, so a caller
 * can compare them with what its window system reports without a conversion:
 * on Windows DISPLAYCONFIG_TARGET_DEVICE_NAME's edidManufactureId /
 * edidProductCodeId (EDID bytes 8-9 / 10-11 little-endian; Samsung Odyssey
 * G90XF: 0x2D4C / 0x785A), on Linux the same little-endian bytes, on macOS
 * @c CGDisplayVendorNumber / @c CGDisplayModelNumber (0x4C2D / 0x785A for the
 * same panel: the vendor is the PNP id read big-endian, i.e. byte-swapped
 * relative to Windows; the product is the same value). Across platforms,
 * compare the vendor after a byte swap or use @ref SrDisplayDescriptor's
 * spelled-out @c edidVendor.
 *
 * Platform status: Windows reports every monitor (@c platformHandle is the
 * HMONITOR); Linux every lit DRM/KMS connector (@c platformHandle = connector
 * id); macOS every online display of the Quartz monitor source
 * (@c platformHandle = CGDirectDisplayID).
 *
 * Call pattern: as @ref srEnumerateDisplays.
 */

/**
 * @struct SrMonitorDescriptor
 * @brief One connected monitor, as @ref srEnumerateMonitors reports it.
 *
 * In C++ the @c sType field defaults to @ref SR_TYPE_MONITOR_DESCRIPTOR via
 * in-class member initialization; in C use the like-named function-style
 * macro.  Strings are NUL-terminated UTF-8 and empty when unknown.  The EDID
 * ids are the platform's native vendor / product numbers (see
 * @ref sr_monitor_enumeration): the raw little-endian values of EDID bytes 8-9
 * and 10-11 on Windows and Linux, @c CGDisplayVendorNumber /
 * @c CGDisplayModelNumber on macOS; not the spelled-out PNP id that
 * @ref SrDisplayDescriptor::edidVendor carries.  There is no backing-scale
 * field (the layout is shared with the other lines and frozen); on macOS derive
 * it as @c nativeWidth / the width in points of @c CGDisplayBounds(platformHandle).
 */
typedef struct SrMonitorDescriptor {
#ifdef __cplusplus
    SrStructureType sType          = SR_TYPE_MONITOR_DESCRIPTOR; /**< @ref SR_TYPE_MONITOR_DESCRIPTOR. */
    void*           pNext          = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    uint64_t        platformHandle = 0;       /**< HMONITOR on Windows; DRM connector id on Linux; CGDirectDisplayID on macOS (not stable across reconnect / sleep). */
    char            connector[32]  = {};      /**< GDI device name ("\\.\DISPLAY1") on Windows; DRM "HDMI-A-1" on Linux; the IOKit port path on macOS. */
    int32_t         x              = 0;       /**< Desktop position, device pixels (macOS: backing pixels, global desktop, origin top-left, y down). */
    int32_t         y              = 0;       /**< Desktop position, device pixels (same frame). */
    int32_t         width          = 0;       /**< Desktop size, device pixels (macOS: the mode's pixel width, not points). */
    int32_t         height         = 0;       /**< Desktop size, device pixels. */
    uint32_t        nativeWidth    = 0;       /**< Panel's preferred (native) mode, pixels; 0 when unknown. */
    uint32_t        nativeHeight   = 0;       /**< Panel's preferred (native) mode, pixels; 0 when unknown. */
    float           refreshHz      = 0.0f;    /**< Current mode's vertical refresh, 0 when unknown. */
    SrBool32        isPrimary      = SR_FALSE;/**< @ref SR_TRUE for the OS primary monitor (macOS: CGMainDisplayID). */
    uint16_t        edidVendor     = 0;       /**< The platform's native EDID vendor number: bytes 8-9 little-endian on Windows / Linux (Samsung 0x2D4C), @c CGDisplayVendorNumber on macOS (0x4C2D); 0 when unknown. */
    uint16_t        edidProduct    = 0;       /**< The platform's native EDID product number: bytes 10-11 little-endian, @c CGDisplayModelNumber on macOS (the same value, 0x785A for the Odyssey G90XF); 0 when unknown. */
    uint32_t        edidSerial     = 0;       /**< EDID bytes 12-15; 0 when the panel has none. */
    char            name[64]       = {};      /**< OS friendly name; built-in laptop panels usually have none (empty). */
    uint64_t        srDisplayId    = 0;       /**< @ref SrDisplayDescriptor::displayId of this monitor, 0 if not an SR display. */
#else
    SrStructureType sType;
    void*           pNext;
    uint64_t        platformHandle;
    char            connector[32];
    int32_t         x;
    int32_t         y;
    int32_t         width;
    int32_t         height;
    uint32_t        nativeWidth;
    uint32_t        nativeHeight;
    float           refreshHz;
    SrBool32        isPrimary;
    uint16_t        edidVendor;
    uint16_t        edidProduct;
    uint32_t        edidSerial;
    char            name[64];
    uint64_t        srDisplayId;
#endif
} SrMonitorDescriptor;

#if !defined(__cplusplus)
/**
 * @def SrMonitorDescriptor
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrMonitorDescriptor with @c sType pre-filled and the remaining
 *        fields zero-defaulted.  C-only.
 */
#define SrMonitorDescriptor(...)                   \
    (SrMonitorDescriptor){                         \
        .sType = SR_TYPE_MONITOR_DESCRIPTOR,       \
        .pNext = NULL,                             \
        __VA_ARGS__                                \
    }
#endif

/**
 * @brief List every connected monitor, SR display or not.
 *
 * See @ref sr_monitor_enumeration.
 *
 * @param[in]     instance  A valid instance handle.
 * @param[in,out] pCount    On input, when @p pMonitors is not @c NULL, the
 *                          array's capacity; on output the number of
 *                          descriptors written (or available, when
 *                          @p pMonitors is @c NULL).  Must not be @c NULL.
 * @param[out]    pMonitors @c NULL to query the count, else an array of
 *                          @c *pCount descriptors whose @c sType is
 *                          @ref SR_TYPE_MONITOR_DESCRIPTOR.
 *
 * @return @ref SR_SUCCESS when every available descriptor was written (or the
 *         count was queried).
 * @return @ref SR_INCOMPLETE when the array was too small; the first
 *         @c *pCount were written.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCount is @c NULL or a
 *         descriptor's @c sType is wrong.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.
 */
SrResult SR_CALL srEnumerateMonitors(SrInstance           instance,
                                     uint32_t*            pCount,
                                     SrMonitorDescriptor* pMonitors);

/* ------------------------------------------------------------------ */
/* Display binding                                                     */
/* ------------------------------------------------------------------ */
/*
 * @section sr_display_binding Binding an object to a chosen SR display
 *
 * Every display, weaver, lens and eye tracker the runtime creates follows the
 * SR display the service considers active. A controller that has chosen a
 * display from @ref srEnumerateDisplays can instead bind an object to it by
 * chaining an @ref SrDisplayBindingInfo on the create-info:
 *
 *  - @c displayId is a value @ref srEnumerateDisplays reported (0 means
 *    "the active display", today's behaviour).
 *  - A bound weaver keeps that display for its whole life: it does not
 *    re-bind when the service's active device changes. Its calibration,
 *    size and orientation are that display's.
 *  - A bound display handle reports that display, its view cone, effective
 *    views and default viewing position included. It never moves to the
 *    active display; if its device goes away it reports that state: while
 *    the service publishes other SR devices but not this one (unplugged,
 *    being replugged), @ref srDisplayIsValid reports @ref SR_FALSE,
 *    @ref srDisplayGetLocation an empty rectangle and
 *    @ref srDisplayGetRefreshRate @ref SR_ERROR_DISPLAY_NOT_FOUND. The other
 *    getters, the identifier included, keep returning the device's
 *    last-known values. While the service publishes no device (every panel
 *    asleep) or cannot be reached, nothing is reported lost. The same handle
 *    is ready again when its device returns.
 *
 * What can be bound: the active display (on Windows, the first one
 * @ref srEnumerateDisplays reports), and on Windows any other
 * @ref SR_DISPLAY_CONFIDENCE_FPC_VERIFIED display whose device has been
 * calibrated on this machine. A display and a weaver bound to it use that
 * device's own calibration, side by side with weavers on the active display
 * in the same process. A lens can be bound to any FPC-verified display, with
 * or without a calibration, and then switches that panel's lens only
 * (@ref sr_lens_binding); a weaver bound to it without external routing asks
 * for that panel's lens, not the active one's. An eye tracker bound to such
 * a display, and a weaver bound to it, see the eyes that display's own camera
 * reports, in that display's frame (@ref sr_eye_tracker_binding); with a
 * service that does not track it, the tracker is refused and the weaver
 * weaves for a viewer fixed at that display's default viewing position.
 *
 * Binding a display or a weaver fails with
 * @ref SR_ERROR_DEVICE_NOT_AVAILABLE for an FPC-verified display whose device
 * has no calibration (it would be woven as another panel); binding anything
 * fails so for an @ref SR_DISPLAY_CONFIDENCE_EDID_ONLY one, which has none
 * at all. An id the enumeration does not report fails with
 * @ref SR_ERROR_DISPLAY_NOT_FOUND. Query @ref SrDisplayBindingCapabilities
 * through @ref srGetRuntimeCapabilities: @c maxBoundDisplays is how many
 * displays can be bound right now, at least 1 (the active display, also
 * before the service has identified it). The live set is the entries
 * @ref srEnumerateDisplays reports as FPC verified whose devices are
 * calibrated, plus the active display; it changes as devices come and go.
 * On Windows this query enumerates the displays, with the same cost and
 * side effects as @ref srEnumerateDisplays.
 *
 * A runtime that predates this structure ignores it and binds the active
 * display; the capability query tells the two apart.
 */

/**
 * @struct SrDisplayBindingInfo
 * @brief Chain on the @c pNext of @ref SrDisplayCreateInfo, any weaver
 *        create-info, @c SrLensCreateInfo or @c SrEyeTrackerCreateInfo to
 *        bind the object to one SR display. See @ref sr_display_binding.
 */
typedef struct SrDisplayBindingInfo {
#ifdef __cplusplus
    SrStructureType sType     = SR_TYPE_DISPLAY_BINDING_INFO; /**< @ref SR_TYPE_DISPLAY_BINDING_INFO. */
    const void*     pNext     = nullptr;                      /**< Pointer to an extension structure, or @c NULL. */
    uint64_t        displayId = 0;                            /**< From @ref SrDisplayDescriptor::displayId; 0 = the active display. */
#else
    SrStructureType sType;
    const void*     pNext;
    uint64_t        displayId;
#endif
} SrDisplayBindingInfo;

#if !defined(__cplusplus)
/**
 * @def SrDisplayBindingInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrDisplayBindingInfo with @c sType pre-filled.  C-only.
 */
#define SrDisplayBindingInfo(...)                  \
    (SrDisplayBindingInfo){                        \
        .sType     = SR_TYPE_DISPLAY_BINDING_INFO, \
        .pNext     = NULL,                         \
        .displayId = 0,                            \
        __VA_ARGS__                                \
    }
#endif

/**
 * @struct SrDisplayBindingCapabilities
 * @brief Whether this runtime honours @ref SrDisplayBindingInfo, and how
 *        many distinct displays can be bound at once.
 *
 * Chain it on the @c pNext of @ref SrRuntimeCapabilities before calling
 * @ref srGetRuntimeCapabilities; a runtime that predates it leaves the
 * fields as initialised (both zero: not supported).
 */
typedef struct SrDisplayBindingCapabilities {
#ifdef __cplusplus
    SrStructureType sType            = SR_TYPE_DISPLAY_BINDING_CAPABILITIES; /**< @ref SR_TYPE_DISPLAY_BINDING_CAPABILITIES. */
    void*           pNext            = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    SrBool32        displayBinding   = SR_FALSE; /**< @ref SR_TRUE if the binding structure is honoured. */
    uint32_t        maxBoundDisplays = 0;        /**< Displays that can be bound now, at least 1: the active one plus, on Windows, every other calibrated FPC-verified one. */
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        displayBinding;
    uint32_t        maxBoundDisplays;
#endif
} SrDisplayBindingCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrDisplayBindingCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrDisplayBindingCapabilities with @c sType pre-filled.  C-only.
 */
#define SrDisplayBindingCapabilities(...)                    \
    (SrDisplayBindingCapabilities){                          \
        .sType            = SR_TYPE_DISPLAY_BINDING_CAPABILITIES, \
        .pNext            = NULL,                            \
        .displayBinding   = SR_FALSE,                        \
        .maxBoundDisplays = 0,                               \
        __VA_ARGS__                                          \
    }
#endif

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_display */

#endif /* SR_DISPLAY_H */
