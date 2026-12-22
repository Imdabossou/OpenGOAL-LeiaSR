/**
 * @file sr_gl.h
 * @brief OpenGL weaver creation and texture binding.
 *
 * This extension header provides functions to create and configure a
 * weaver backed by an OpenGL context. Once the weaver handle is
 * obtained through @ref srCreateWeaverGL, all common weaver operations
 * declared in @ref sr_weaver.h are available.
 *
 * This header does @b not include any OpenGL headers. Instead, it
 * defines its own lightweight typedefs (@ref SrGLuint, @ref SrGLenum)
 * that are binary-compatible with the standard GL types, avoiding
 * header pollution and loader conflicts.
 *
 * The caller must ensure that a valid OpenGL context is current on the
 * calling thread before invoking any function in this header.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_gl OpenGL
 * @ingroup sr_c_weaver
 * @brief OpenGL weaver creation and texture binding.
 * @{
 */

#ifndef SR_GL_H
#define SR_GL_H
#include <stdint.h>

#include "sr_types.h"

/* Do NOT include GL headers -- define our own typedefs. */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* GL type aliases                                                     */
/* ------------------------------------------------------------------ */

/**
 * @typedef SrGLuint
 * @brief Lightweight alias for OpenGL @c GLuint.
 *
 * Binary-compatible with @c GLuint on all platforms. Used for texture
 * names and other GL object identifiers.
 */
typedef unsigned int SrGLuint;

/**
 * @typedef SrGLenum
 * @brief Lightweight alias for OpenGL @c GLenum.
 *
 * Binary-compatible with @c GLenum on all platforms. Used for format
 * and target enumerants.
 */
typedef unsigned int SrGLenum;

/* ------------------------------------------------------------------ */
/* Create-info structure                                               */
/* ------------------------------------------------------------------ */

/**
 * @struct SrWeaverCreateInfoGL
 * @brief Parameters for creating an OpenGL backed weaver.
 *
 * Pass this structure to @ref srCreateWeaverGL. In C++ the @c sType
 * field defaults to @ref SR_TYPE_WEAVER_CREATE_INFO_GL via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, for example, 
 * @code SrWeaverCreateInfoGL ci = SrWeaverCreateInfoGL(.window = hwnd); @endcode
 *
 * The weaver assumes that a valid OpenGL context is current on the
 * calling thread at creation time and during all subsequent calls.
 */
typedef struct SrWeaverCreateInfoGL {
#ifdef __cplusplus
    SrStructureType       sType  = SR_TYPE_WEAVER_CREATE_INFO_GL; /**< @ref SR_TYPE_WEAVER_CREATE_INFO_GL. */
    const void*           pNext  = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    SrNativeWindowHandle  window = 0;       /**< Target window handle. The weaver uses this to
                                                 determine display geometry and track window
                                                 position changes. */
#else
    SrStructureType       sType;
    const void*           pNext;
    SrNativeWindowHandle  window;
#endif
} SrWeaverCreateInfoGL;

#if !defined(__cplusplus)
/**
 * @def SrWeaverCreateInfoGL
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverCreateInfoGL with @c sType pre-filled and the
 *        remaining fields zero-defaulted. C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrWeaverCreateInfoGL(...)                       \
    (SrWeaverCreateInfoGL){                             \
        .sType  = SR_TYPE_WEAVER_CREATE_INFO_GL,        \
        .pNext  = NULL,                                 \
        .window = 0,                                    \
        __VA_ARGS__                                     \
    }
#endif

/* ------------------------------------------------------------------ */
/* Weaver creation                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a weaver backed by the current OpenGL context.
 *
 * A valid OpenGL context must be current on the calling thread. On
 * success, a new @ref SrWeaver handle is written to @p pWeaver. The
 * weaver must be destroyed with @ref srDestroyWeaver when no longer
 * needed.
 *
 * @param inst        A valid instance handle.
 * @param pCreateInfo Pointer to a @ref SrWeaverCreateInfoGL structure.
 * @param pWeaver     Pointer that receives the new weaver handle on
 *                    success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p inst is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or
 *         @p pWeaver is @c NULL, or if required fields are missing.
 * @return @ref SR_ERROR_RUNTIME_FAILURE if the OpenGL context is
 *         incompatible or could not be initialised.
 *
 * @see srDestroyWeaver
 */
SrResult SR_CALL srCreateWeaverGL(SrInstance                   inst,
                                  const SrWeaverCreateInfoGL*  pCreateInfo,
                                  SrWeaver*                    pWeaver);

/* ------------------------------------------------------------------ */
/* Texture binding                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Bind a stereo input texture for the OpenGL weaver.
 *
 * The texture should contain the left and right views in a
 * side-by-side layout. The weaver will sample from this texture
 * during the next call to @ref srWeaverWeave.
 *
 * @param weaver   A valid weaver handle created with
 *                 @ref srCreateWeaverGL.
 * @param texture  An OpenGL texture name (for example, from @c glGenTextures).
 * @param width    Width of the texture in pixels.
 * @param height   Height of the texture in pixels.
 * @param format   The OpenGL internal format of the texture (for example, 
 *                 @c GL_RGBA8), passed as @ref SrGLenum.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p texture is 0 or
 *         dimensions are non-positive.
 */
SrResult SR_CALL srWeaverSetInputTextureGL(SrWeaver  weaver,
                                           SrGLuint  texture,
                                           int32_t   width,
                                           int32_t   height,
                                           SrGLenum  format);

/* ------------------------------------------------------------------ */
/* 2D layer compose (ST-5801)                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Hand the OpenGL weaver this frame's 2D layer to composite.
 *
 * The OpenGL counterpart of @ref srWeaverSetComposeInputsDX11, with the same
 * contract. This has an effect only while @ref srWeaverSetComposeOrder is set to
 * something other than @ref SR_COMPOSE_ORDER_NONE. The compose rule is
 * documented at @ref srWeaverSetComposeOrder as follows:
 * @code out = layer.rgb + (1 - layer.a) * encode(weave(L, R)) @endcode
 * with anti-crosstalk included in @c weave.
 *
 * @par Layer contract
 *  - The same size as the weaver's viewport (the @c GL_VIEWPORT bound when
 *    @ref srWeaverWeave runs); @p width and @p height must equal it.
 *    Pixels outside the layer get no 2D content.
 *  - Top-left origin, as for Direct3D 11 and Vulkan: the texture's first
 *    row (texel @c y = 0) lands on the viewport's TOP row. This is the
 *    opposite of what drawing into a framebuffer object with an unflipped
 *    projection produces, so an application that renders its layer with
 *    OpenGL flips it vertically while drawing it. The weaver flips when it
 *    samples; the API is the same on every backend.
 *  - A @c GL_TEXTURE_2D with internal format @c GL_RGBA8 (UNORM). Not
 *    @c GL_SRGB8_ALPHA8: the weaver reads the stored values as they are,
 *    and an sRGB texture would be decoded by the sampler.
 *  - Premultiplied alpha.
 *  - Values are encoded sRGB, that is, exactly what would be written to an
 *    8-bit default framebuffer. The weaver blends them in encoded space,
 *    and an opaque texel reaches the output unchanged in each of the three
 *    output modes the weaver detects at weave time:
 *    - shader-converted (@ref srWeaverSetShaderSRGBConversion write on):
 *      the weave is encoded with the IEC sRGB curve, blended, and decoded with it;
 *    - hardware-sRGB target (@c GL_FRAMEBUFFER_SRGB enabled and an sRGB
 *      colour attachment): the same through the true sRGB curve;
 *    - plain encoded target (both conversions off): no curve at all, the
 *      layer is blended directly over the woven values, which matches
 *      painting it after @ref srWeaverWeave.
 *  - Text antialiasing must be grayscale. Subpixel (ClearType-style)
 *    antialiasing assumes a subpixel layout that the lens rearranges, and
 *    its per-channel coverage cannot be expressed in one alpha.
 *  - Rendered for the same frame as the input views passed to
 *    @ref srWeaverSetInputTextureGL.
 *  - Alpha marks where 2D covers the output: 1 = 2D only, 0 = woven 3D
 *    only. A transparent "hole" over a 3D canvas is simply alpha 0.
 *
 * @par Why the size is passed
 * OpenGL cannot tell the size of a texture name without a
 * @c glGetTexLevelParameteriv query, a driver round trip that can stall the
 * pipeline on the weaver's per-frame path; and the size decides the
 * weaver's cache sizes and its reuse key every frame. The application
 * knows the size it allocated, so it passes it, as it does for
 * @ref srWeaverSetInputTextureGL. (The Vulkan entry point needs no size:
 * a view's image extent cannot be queried there at all, so the contract
 * alone fixes it to the viewport.)
 *
 * @par What the weaver does with the layer
 * As for @ref srWeaverSetComposeInputsDX11: while tracking, each output
 * subpixel shows the layer averaged over a box one lens period wide,
 * centred on that subpixel, and extended along the slanted lens over one
 * colour cycle, in linear light; @ref srWeaverSetComposeFilterStrength
 * trades that filter against sharpness. Without tracking the layer is
 * composited unfiltered. For QA, @c [Weaver] @c compose_filter in
 * @c sr_config.ini selects @c subpixel (default), @c lenslet or @c off.
 *
 * @par Lifetime
 * The inputs apply to the NEXT @ref srWeaverWeave only: a frame that does
 * not call this function again is woven with no layer. Calling it twice
 * before a weave replaces the earlier inputs. The texture must belong to
 * the context (or share group) current when @ref srWeaverWeave runs, and
 * must stay alive and unmodified until then. The weaver does not take
 * ownership.
 *
 * @param weaver        A valid weaver handle created with
 *                      @ref srCreateWeaverGL.
 * @param layer2D       This frame's 2D layer (a texture name), or 0 for none.
 * @param width         Width of @p layer2D in pixels (ignored when it is 0).
 * @param height        Height of @p layer2D in pixels (ignored when it is 0).
 * @param zoneCoverage  Reserved for a future version (ST-5800); must be 0.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not an OpenGL
 *         weaver, if @p zoneCoverage is not 0, or if @p layer2D is not 0
 *         and @p width or @p height is not positive.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if this weaver cannot
 *         composite a 2D layer (paint it after @ref srWeaverWeave instead).
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function. An application should then paint its
 *         2D layer after @ref srWeaverWeave, as before.
 *
 * @code
 * srWeaverSetComposeOrder(weaver, SR_COMPOSE_ORDER_2D_OVER);   // once
 * // every frame:
 * srWeaverSetInputTextureGL(weaver, viewsTex, w, h, GL_RGBA8);
 * srWeaverSetComposeInputsGL(weaver, layerTex, vpWidth, vpHeight, 0);
 * srWeaverWeave(weaver);
 * @endcode
 *
 * @see srWeaverSetComposeOrder
 * @see srWeaverSetComposeLayerUnchanged
 * @see srWeaverSetComposeFilterStrength
 * @see srWeaverSetComposeInputsVulkan
 */
SrResult SR_CALL srWeaverSetComposeInputsGL(SrWeaver weaver,
                                            SrGLuint layer2D,
                                            int32_t  width,
                                            int32_t  height,
                                            SrGLuint zoneCoverage);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_gl */

#endif /* SR_GL_H */
