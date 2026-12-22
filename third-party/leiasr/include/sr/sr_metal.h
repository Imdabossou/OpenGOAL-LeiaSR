/**
 * @file sr_metal.h
 * @brief Metal weaver creation, texture binding, and state setup.
 *
 * This extension header provides functions to create and configure a
 * weaver backed by a Metal device.  Once the weaver handle is obtained
 * through @ref srCreateWeaverMetal, all common weaver operations declared
 * in @ref sr_weaver.h are available.
 *
 * The Metal weaver records its interlacing commands into an
 * application-provided command buffer and renders into an
 * application-provided output texture.  The caller owns the drawable,
 * command buffer submission, and synchronisation.
 *
 * This header does @b not include any Apple headers.  Instead it defines
 * its own opaque handle typedefs that are binary-compatible with the
 * corresponding Objective-C object pointers, avoiding header pollution
 * and Objective-C/C++ language-mode conflicts.
 *
 * @note Handles are the app's Objective-C objects passed as untyped
 * pointers (e.g. @c (__bridge @c void*)id<MTLDevice>).  They are
 * non-owning: the app is responsible for keeping the underlying objects
 * alive for the entire lifetime of the weaver.
 *
 * @copyright Copyright (c) Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_metal Metal
 * @ingroup sr_c_weaver
 * @brief Metal weaver creation, texture binding, and state setup.
 * @{
 */

#ifndef SR_METAL_H
#define SR_METAL_H

#include "sr_types.h"

/* Do NOT include Apple headers -- define our own opaque typedefs. */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Metal handle aliases                                                */
/* ------------------------------------------------------------------ */

/** @brief Opaque alias for an Objective-C @c id<MTLDevice>. */
typedef void*    SrMetalDevice;
/** @brief Opaque alias for an Objective-C @c id<MTLCommandQueue>. */
typedef void*    SrMetalCommandQueue;
/** @brief Opaque alias for an Objective-C @c id<MTLCommandBuffer>. */
typedef void*    SrMetalCommandBuffer;
/** @brief Opaque alias for an Objective-C @c id<MTLTexture>. */
typedef void*    SrMetalTexture;

/**
 * @typedef SrMetalPixelFormat
 * @brief Alias for a Metal @c MTLPixelFormat enumerant.
 *
 * @c MTLPixelFormat is an @c NSUInteger (8 bytes on 64-bit Apple
 * platforms), but its values all fit comfortably in 32 bits.  This
 * deliberately narrows the ABI to @c int32_t, matching @ref SrVkFormat
 * and @ref SrGLenum, so that the create-info structs and dispatch-table
 * slots stay uniform 32-bit across all graphics backends.  Callers pass
 * the @c MTLPixelFormat value cast to @c int32_t.
 */
typedef int32_t  SrMetalPixelFormat;

/* ------------------------------------------------------------------ */
/* Create-info structure                                               */
/* ------------------------------------------------------------------ */

/**
 * @struct SrWeaverCreateInfoMetal
 * @brief Parameters for creating a Metal backed weaver.
 *
 * Pass this structure to @ref srCreateWeaverMetal.  In C++ the @c sType
 * field defaults to @ref SR_TYPE_WEAVER_CREATE_INFO_METAL via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, e.g.
 * @code SrWeaverCreateInfoMetal ci = SrWeaverCreateInfoMetal(.device = dev, .commandQueue = queue); @endcode
 *
 * The caller is responsible for keeping the Metal device and command
 * queue alive for the entire lifetime of the weaver.
 */
typedef struct SrWeaverCreateInfoMetal {
#ifdef __cplusplus
    SrStructureType       sType        = SR_TYPE_WEAVER_CREATE_INFO_METAL; /**< @ref SR_TYPE_WEAVER_CREATE_INFO_METAL. */
    const void*           pNext        = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    SrMetalDevice         device       = nullptr; /**< The Metal device used for resource creation. */
    SrMetalCommandQueue   commandQueue = nullptr; /**< The Metal command queue commands are submitted on. */
    SrNativeWindowHandle  window       = 0;       /**< Target window handle (@c NSWindow*), or @c NULL
                                                       for windowless (texture-in / weave-out). Used only
                                                       for display geometry / window tracking. */
#else
    SrStructureType       sType;
    const void*           pNext;
    SrMetalDevice         device;
    SrMetalCommandQueue   commandQueue;
    SrNativeWindowHandle  window;
#endif
} SrWeaverCreateInfoMetal;

#if !defined(__cplusplus)
/**
 * @def SrWeaverCreateInfoMetal
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverCreateInfoMetal with @c sType pre-filled and the
 *        remaining fields zero/null-defaulted.  C-only; C++ uses the
 *        in-class member defaults instead.
 */
#define SrWeaverCreateInfoMetal(...)                       \
    (SrWeaverCreateInfoMetal){                              \
        .sType        = SR_TYPE_WEAVER_CREATE_INFO_METAL,   \
        .pNext        = NULL,                                \
        .device       = NULL,                                \
        .commandQueue = NULL,                                \
        .window       = 0,                                   \
        __VA_ARGS__                                          \
    }
#endif

/* ------------------------------------------------------------------ */
/* Weaver creation                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a weaver backed by a Metal device.
 *
 * On success, a new @ref SrWeaver handle is written to @p pWeaver.  The
 * weaver must be destroyed with @ref srDestroyWeaver when no longer needed.
 *
 * @param inst        A valid instance handle.
 * @param pCreateInfo Pointer to a @ref SrWeaverCreateInfoMetal structure.
 * @param pWeaver     Pointer that receives the new weaver handle on success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p inst is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or @p pWeaver
 *         is @c NULL, or if required fields are missing.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the runtime was built
 *         without Metal support (e.g. on an unsupported platform).
 *
 * @see srDestroyWeaver
 */
SrResult SR_CALL srCreateWeaverMetal(SrInstance                       inst,
                                     const SrWeaverCreateInfoMetal*   pCreateInfo,
                                     SrWeaver*                        pWeaver);

/* ------------------------------------------------------------------ */
/* Texture binding                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Bind a stereo input texture for the Metal weaver.
 *
 * The texture should contain the left and right views in a side-by-side
 * layout.  The weaver samples from it during the next call to
 * @ref srWeaverWeave.
 *
 * @param weaver  A valid weaver handle created with @ref srCreateWeaverMetal.
 * @param texture A @ref SrMetalTexture (@c id<MTLTexture>) of the source texture.
 * @param width   Width of the texture in pixels.
 * @param height  Height of the texture in pixels.
 * @param format  The @ref SrMetalPixelFormat (@c MTLPixelFormat) of the texture.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Metal weaver.
 */
SrResult SR_CALL srWeaverSetInputTextureMetal(SrWeaver            weaver,
                                              SrMetalTexture       texture,
                                              uint32_t             width,
                                              uint32_t             height,
                                              SrMetalPixelFormat   format);

/**
 * @brief Bind separate left/right stereo input textures for the Metal weaver.
 *
 * Unlike @ref srWeaverSetInputTextureMetal, this variant takes the left
 * and right views as two independent textures rather than a single
 * side-by-side texture.  The weaver samples from both during the next
 * call to @ref srWeaverWeave.
 *
 * @param weaver A valid weaver handle created with @ref srCreateWeaverMetal.
 * @param left   A @ref SrMetalTexture (@c id<MTLTexture>) for the left eye view.
 * @param right  A @ref SrMetalTexture (@c id<MTLTexture>) for the right eye view.
 * @param width  Width of each texture in pixels.
 * @param height Height of each texture in pixels.
 * @param format The @ref SrMetalPixelFormat (@c MTLPixelFormat) of both textures.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Metal weaver.
 */
SrResult SR_CALL srWeaverSetInputTexturesMetal(SrWeaver            weaver,
                                               SrMetalTexture       left,
                                               SrMetalTexture       right,
                                               uint32_t             width,
                                               uint32_t             height,
                                               SrMetalPixelFormat   format);

/* ------------------------------------------------------------------ */
/* Output texture                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the texture that the Metal weaver renders into.
 *
 * @param weaver  A valid weaver handle created with @ref srCreateWeaverMetal.
 * @param texture A @ref SrMetalTexture (@c id<MTLTexture>) to render into.
 * @param width   Width of the texture in pixels.
 * @param height  Height of the texture in pixels.
 * @param format  The @ref SrMetalPixelFormat (@c MTLPixelFormat) of the texture.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Metal weaver.
 */
SrResult SR_CALL srWeaverSetOutputTextureMetal(SrWeaver            weaver,
                                               SrMetalTexture       texture,
                                               uint32_t             width,
                                               uint32_t             height,
                                               SrMetalPixelFormat   format);

/* ------------------------------------------------------------------ */
/* Command buffer                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the command buffer into which the weaver records its
 *        interlacing commands.
 *
 * The command buffer must not yet be committed when passed and must
 * remain valid until after @ref srWeaverWeave returns.  This must be
 * called at least once before @ref srWeaverWeave.
 *
 * @param weaver        A valid weaver handle created with @ref srCreateWeaverMetal.
 * @param commandBuffer A @ref SrMetalCommandBuffer (@c id<MTLCommandBuffer>)
 *                      that has not yet been committed.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Metal weaver.
 */
SrResult SR_CALL srWeaverSetCommandBufferMetal(SrWeaver               weaver,
                                               SrMetalCommandBuffer    commandBuffer);

/* ------------------------------------------------------------------ */
/* Viewport                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the viewport for the Metal weaver's interlacing pass.
 *
 * Parameters are the pixel bounds of the viewport rectangle.
 *
 * @param weaver A valid weaver handle created with @ref srCreateWeaverMetal.
 * @param left   Left edge of the viewport (inclusive).
 * @param top    Top edge of the viewport (inclusive).
 * @param right  Right edge of the viewport (exclusive).
 * @param bottom Bottom edge of the viewport (exclusive).
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetViewportMetal(SrWeaver weaver,
                                          int32_t  left,
                                          int32_t  top,
                                          int32_t  right,
                                          int32_t  bottom);

/* ------------------------------------------------------------------ */
/* Scissor rectangle                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the scissor rectangle for the Metal weaver's interlacing pass.
 *
 * @param weaver A valid weaver handle created with @ref srCreateWeaverMetal.
 * @param left   Left edge of the scissor rectangle (inclusive).
 * @param top    Top edge of the scissor rectangle (inclusive).
 * @param right  Right edge of the scissor rectangle (exclusive).
 * @param bottom Bottom edge of the scissor rectangle (exclusive).
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetScissorRectMetal(SrWeaver weaver,
                                             int32_t  left,
                                             int32_t  top,
                                             int32_t  right,
                                             int32_t  bottom);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_metal */

#endif /* SR_METAL_H */
