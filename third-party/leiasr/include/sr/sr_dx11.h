/**
 * @file sr_dx11.h
 * @brief Direct3D 11 weaver creation and texture binding.
 *
 * This extension header provides functions to create and configure a
 * weaver backed by a Direct3D 11 device context. Once the weaver
 * handle is obtained through @ref srCreateWeaverDX11, all common
 * weaver operations declared in @ref sr_weaver.h are available.
 *
 * @note This header includes @c <d3d11.h>.  It is only meaningful on
 * Windows and should not be included on other platforms.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_dx11 Direct3D 11
 * @ingroup sr_c_weaver
 * @brief Direct3D 11 weaver creation and texture binding.
 * @{
 */

#ifndef SR_DX11_H
#define SR_DX11_H
#include <stdint.h>

#include "sr_types.h"
#include <d3d11.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Create-info structure                                               */
/* ------------------------------------------------------------------ */

/**
 * @struct SrWeaverCreateInfoDX11
 * @brief Parameters for creating a Direct3D 11 backed weaver.
 *
 * Pass this structure to @ref srCreateWeaverDX11. In C++ the @c sType
 * field defaults to @ref SR_TYPE_WEAVER_CREATE_INFO_DX11 via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, for example, 
 * @code SrWeaverCreateInfoDX11 ci = SrWeaverCreateInfoDX11(.d3d11Context = ctx, .window = hwnd); @endcode
 *
 * The caller is responsible for keeping the D3D11 device context alive
 * for the entire lifetime of the weaver.
 */
typedef struct SrWeaverCreateInfoDX11 {
#ifdef __cplusplus
    SrStructureType       sType        = SR_TYPE_WEAVER_CREATE_INFO_DX11; /**< @ref SR_TYPE_WEAVER_CREATE_INFO_DX11. */
    const void*           pNext        = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    ID3D11DeviceContext*  d3d11Context = nullptr; /**< The immediate device context. The weaver uses
                                                       this context for all GPU operations. */
    SrNativeWindowHandle  window       = 0;       /**< Target window handle. The weaver uses this to
                                                       determine display geometry and track window
                                                       position changes. */
#else
    SrStructureType       sType;
    const void*           pNext;
    ID3D11DeviceContext*  d3d11Context;
    SrNativeWindowHandle  window;
#endif
} SrWeaverCreateInfoDX11;

#if !defined(__cplusplus)
/**
 * @def SrWeaverCreateInfoDX11
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverCreateInfoDX11 with @c sType pre-filled and the
 *        remaining fields zero/null-defaulted.  C-only; C++ uses the
 *        in-class member defaults instead.
 */
#define SrWeaverCreateInfoDX11(...)                            \
    (SrWeaverCreateInfoDX11){                                  \
        .sType        = SR_TYPE_WEAVER_CREATE_INFO_DX11,       \
        .pNext        = NULL,                                  \
        .d3d11Context = NULL,                                  \
        .window       = 0,                                     \
        __VA_ARGS__                                            \
    }
#endif

/* ------------------------------------------------------------------ */
/* Weaver creation                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a weaver backed by a Direct3D 11 device context.
 *
 * On success, a new @ref SrWeaver handle is written to @p pWeaver.
 * The weaver must be destroyed with @ref srDestroyWeaver when no
 * longer needed.
 *
 * @param inst        A valid instance handle.
 * @param pCreateInfo Pointer to a @ref SrWeaverCreateInfoDX11 structure
 *                    describing the D3D11 resources.
 * @param pWeaver     Pointer that receives the new weaver handle on
 *                    success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p inst is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or
 *         @p pWeaver is @c NULL, or if required fields are missing.
 * @return @ref SR_ERROR_RUNTIME_FAILURE if the D3D11 device is
 *         incompatible or could not be initialised.
 *
 * @see srDestroyWeaver
 */
SrResult SR_CALL srCreateWeaverDX11(SrInstance                     inst,
                                    const SrWeaverCreateInfoDX11*  pCreateInfo,
                                    SrWeaver*                      pWeaver);

/* ------------------------------------------------------------------ */
/* Texture binding                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Bind a stereo input texture for the D3D11 weaver.
 *
 * The texture should contain the left and right views in a
 * side-by-side layout. The weaver will sample from this resource
 * during the next call to @ref srWeaverWeave.
 *
 * @param weaver      A valid weaver handle created with
 *                    @ref srCreateWeaverDX11.
 * @param texture     A shader resource view referencing the stereo
 *                    source texture.
 * @param width       Width of the texture in pixels.
 * @param height      Height of the texture in pixels.
 * @param dxgiFormat  The @c DXGI_FORMAT of the texture, passed as
 *                    @c int32_t to avoid pulling in additional headers.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p texture is @c NULL
 *         or dimensions are non-positive.
 */
SrResult SR_CALL srWeaverSetInputTextureDX11(SrWeaver                  weaver,
                                             ID3D11ShaderResourceView* texture,
                                             int32_t                   width,
                                             int32_t                   height,
                                             int32_t                   dxgiFormat);

/* ------------------------------------------------------------------ */
/* Context replacement                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Replace the D3D11 device context used by the weaver.
 *
 * Call this function if the application needs to change the immediate
 * device context after weaver creation (for example, after a device
 * reset). The new context must belong to the same @c ID3D11Device
 * that was used when the weaver was created.
 *
 * @param weaver   A valid weaver handle created with
 *                 @ref srCreateWeaverDX11.
 * @param context  The new immediate device context.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p context is @c NULL.
 */
SrResult SR_CALL srWeaverSetContextDX11(SrWeaver             weaver,
                                        ID3D11DeviceContext*  context);

/* ------------------------------------------------------------------ */
/* 2D layer compose                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Hand the weaver this frame's 2D layer to composite, and optionally
 *        where the screen's lens is on.
 *
 * Has an effect only while @ref srWeaverSetComposeOrder is set to
 * something other than @ref SR_COMPOSE_ORDER_NONE. The compose rule is
 * documented at @ref srWeaverSetComposeOrder as follows:
 * @code out = layer.rgb + (1 - layer.a) * encode(weave(L, R)) @endcode
 * with anti-crosstalk included in @c weave.
 *
 * @par Layer contract
 *  - The same size as the weaver's viewport (the viewport bound when
 *    @ref srWeaverWeave runs); texel (0,0) lands on the viewport's
 *    top-left pixel. Pixels outside the layer get no 2D content.
 *  - An RGBA8 or BGRA8 texture viewed through a @c _UNORM (not
 *    @c _UNORM_SRGB) shader resource view.
 *  - Premultiplied alpha.
 *  - Values are encoded sRGB, i.e., exactly what would be written to an
 *    8-bit swap chain. The weaver blends them in encoded space, and an
 *    opaque texel reaches the output unchanged in each of the three output
 *    modes the weaver detects at weave time:
 *    - shader-converted (@ref srWeaverSetShaderSRGBConversion write on):
 *      the weave is encoded with the IEC sRGB curve, blended, and decoded with it;
 *    - hardware-sRGB target (the bound render target view is
 *      @c _UNORM_SRGB): the same through the true sRGB curve;
 *    - plain encoded target (a @c _UNORM view with both conversions off):
 *      no curve at all, the layer is blended directly over the woven
 *      values, which matches painting it after @ref srWeaverWeave.
 *  - Text antialiasing must be grayscale. ClearType assumes a subpixel
 *    layout that the lens rearranges, and its per-channel coverage cannot
 *    be expressed in one alpha.
 *  - Rendered for the same frame as the input views passed to
 *    @ref srWeaverSetInputTextureDX11.
 *  - Alpha marks where 2D covers the output: 1 = 2D only, 0 = woven 3D
 *    only. A transparent "hole" over a 3D canvas is simply alpha 0.
 *
 * @par What the weaver does with the layer
 * While tracking, each output subpixel shows the layer averaged over a box
 * one lens period wide, centered on that subpixel, and extended along the
 * slanted lens over one colour cycle, so all three colours of a lenslet
 * see the same value.  The box does not depend on where the eyes are, so
 * tracking latency cannot make it jump.  The average is taken in linear
 * light.  Resolution per eye is therefore one lens period horizontally by
 * one colour cycle along the lens; finer detail is averaged rather than
 * split between the eyes.  The box follows the lens calibration and needs
 * no per-panel configuration.  Where the layer is fully transparent over
 * the whole box, the output equals the weave bit for bit.  Where the box
 * covers both a hole and opaque layer, the pixel is part layer and part
 * weave, on both sides of the hole's edge.  The band's reach is fixed by
 * the filter's box, which follows the lens, not by the edge's direction:
 * across the lenses half a lens period, plus half the lens slant over one
 * colour cycle, plus about two pixels (the subpixel offset and the
 * bilinear read of the filtered layer); along the lenses half a colour
 * cycle plus a pixel.  In landscape "across the lenses" is horizontal, so
 * a vertical hole edge is padded by the across reach and a horizontal
 * edge by the along reach; on a portrait-rotated panel the lenses run
 * nearly horizontally on screen and the two swap.  While the layer is
 * changing (motion mode) a landscape panel holds the filtered layer on a
 * grid one lens period by one colour cycle apart and interpolates it,
 * which adds up to one more lens period across and one more colour cycle
 * along; a portrait panel keeps the exact filter in motion mode too.
 * The input views must hold valid content over that band, past the 3D
 * content's own edge, or whatever they do hold (a cleared black, say)
 * shows as a line around the hole.  On current panels the band is a few
 * pixels; repeating the 3D content's edge pixels some 16 pixels outward
 * covers it with margin.  Where the
 * weaver shows the left view instead of weaving (outside the 3D display,
 * or without tracking while @c show_left_view_when_not_tracking is @c on,
 * its default, or @c "on with shader", the same with a pulse animation
 * drawn on the left view) the layer is composited unfiltered; with that setting
 * @c off the weaver keeps weaving without tracking, and filters.  With
 * @ref SR_COMPOSE_ORDER_2D_UNDER the same filtered layer goes beneath the
 * woven views instead (see @ref srWeaverSetComposeOrder).  For QA, the
 * @c [Weaver] @c compose_filter key in @c sr_config.ini selects
 * @c subpixel (default), @c lenslet (the same box centered on the lenslet
 * the subpixel sits under) or @c off (the texel under the pixel).
 *
 * @par Zone map
 * A screen whose lens can be switched locally has 3D zones (lens on) and
 * 2D zones (lens off). In a 2D zone the panel's pixels are seen natively,
 * so weaving or lens-filtering there would show interlaced or blurred
 * content.  @p zoneCoverage tells the weaver where the lens is on:
 *  - A shader resource view of a 2D texture with one channel, in one of
 *    the formats @c DXGI_FORMAT_R8_UNORM (preferred), @c R16_UNORM,
 *    @c R16_FLOAT, @c R32_FLOAT or @c A8_UNORM.
 *  - Any size: it is stretched over the weaver's viewport (texel 0,0 at
 *    the viewport's top-left, as for the layer; not the window) and
 *    sampled bilinearly from the view's most detailed mip only, with no
 *    mip filtering.  A map larger than the viewport is therefore
 *    decimated and aliases at sharp zone edges: use one no larger than
 *    the viewport, or a view whose @c MostDetailedMip selects such a
 *    level.  A lower-resolution map works.
 *  - 1 = lens on (3D zone), 0 = lens off (2D zone), fractional values
 *    across the hardware's transition band. Pass the smaller of where you
 *    want 3D and where the lens actually is on.
 *  - @c NULL means 3D everywhere: exactly the output without a map.
 *
 * Per pixel the weaver blends, by the zone value and in the space the
 * compose blends in, between the compose described above (zone 1) and
 * what a 2D screen would show (zone 0): the layer's texel under the pixel,
 * not filtered, composited over the unwoven left view.  The filter
 * strength does not change with the zone.  The map is used only on frames
 * that composite a layer: passed with a @c NULL @p layer2D, or while the
 * order is @ref SR_COMPOSE_ORDER_NONE, it is accepted and ignored (the
 * weaver logs that once).  It also has no effect where the weaver shows
 * the left view instead of weaving (see above): every pixel is shown as
 * 2D there already.  When the weaver weaves without tracking
 * (@c show_left_view_when_not_tracking @c off) the map applies as while
 * tracking.  The lens filter is also skipped where the
 * zone is 0 over its whole reach.  A client that declares frames unchanged
 * or names dirty rectangles must therefore treat a change of the map as a
 * change of the layer in that area (see
 * @ref srWeaverSetComposeLayerDirtyRects).
 *
 * @par Probing for the zone map and 2D under
 * The zone map and @ref SR_COMPOSE_ORDER_2D_UNDER arrived in the same
 * runtime, so probe with the order, whose answer is unambiguous: a
 * runtime from before both answers @ref SR_ERROR_FEATURE_NOT_SUPPORTED to
 * @ref srWeaverSetComposeOrder with @ref SR_COMPOSE_ORDER_2D_UNDER on a
 * Direct3D 11 weaver (fall back to @ref SR_COMPOSE_ORDER_2D_OVER, and
 * pass @c NULL for @p zoneCoverage: the layer is then composited as on an
 * all-3D screen).  Set the order you want afterwards; it is sticky.  Do
 * not probe with the map: @ref SR_ERROR_VALIDATION_FAILURE for a non-NULL
 * @p zoneCoverage means "no zone map" from an older runtime but "this view
 * is not a usable map" from a current one, and the two cannot be told
 * apart from this call.
 *
 * @par Lifetime
 * Both inputs apply to the NEXT @ref srWeaverWeave only.  The weaver
 * AddRefs each view here and releases it at the end of that weave, so a
 * stale layer or zone map is never reused, and no reference is held
 * beyond that weave: a frame that does not call this function
 * again is woven with no layer.  Calling it twice before a weave replaces
 * the earlier views.  The views must belong to the device the weaver was
 * created on and be bindable as pixel-shader resources on its context.
 *
 * @param weaver        A valid weaver handle created with
 *                      @ref srCreateWeaverDX11.
 * @param layer2D       This frame's 2D layer, or @c NULL for none.
 * @param zoneCoverage  This frame's zone map (see above), or @c NULL for
 *                      3D everywhere.  Ignored without a layer.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a
 *         Direct3D 11 weaver, or if @p zoneCoverage is not a 2D texture
 *         view in one of the formats above (a runtime that predates the
 *         zone map returns this for any non-NULL @p zoneCoverage; see
 *         "Probing" above); nothing is set then.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if the runtime's Direct3D 11
 *         weaver cannot composite a 2D layer.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function.  An application should then paint its
 *         2D layer after @ref srWeaverWeave, as before.
 *
 * @note Call on the thread that calls @ref srWeaverWeave.
 *
 * @code
 * srWeaverSetComposeOrder(weaver, SR_COMPOSE_ORDER_2D_OVER);   // once
 * // every frame:
 * srWeaverSetInputTextureDX11(weaver, viewsSRV, w, h, fmt);
 * srWeaverSetComposeInputsDX11(weaver, layerSRV, NULL);
 * srWeaverWeave(weaver);
 * @endcode
 *
 * @see srWeaverSetComposeOrder
 * @see srWeaverSetComposeLayerUnchanged
 * @see srWeaverSetComposeLayerDirtyRects
 * @see srWeaverSetComposeFilterStrength
 */
SrResult SR_CALL srWeaverSetComposeInputsDX11(SrWeaver                  weaver,
                                              ID3D11ShaderResourceView* layer2D,
                                              ID3D11ShaderResourceView* zoneCoverage);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_dx11 */

#endif /* SR_DX11_H */
