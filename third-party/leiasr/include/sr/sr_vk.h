/**
 * @file sr_vk.h
 * @brief Vulkan weaver creation, texture binding, and state setup.
 *
 * This extension header provides functions to create and configure a
 * weaver backed by a Vulkan device. Once the weaver handle is obtained
 * through @ref srCreateWeaverVulkan, all common weaver operations declared
 * in @ref sr_weaver.h are available.
 *
 * The Vulkan weaver records its interlacing commands into an
 * application-provided command buffer and renders into an
 * application-provided framebuffer. The caller owns the swapchain,
 * command buffer submission, and synchronization.
 *
 * This header does @b not include any Vulkan headers. Instead it defines
 * its own opaque handle typedefs that are binary-compatible with the
 * Vulkan handle types on 64-bit platforms, avoiding header pollution and
 * loader conflicts.
 *
 * @note 64-bit only. Dispatchable handles are passed as @c void* and
 * non-dispatchable handles as @c uint64_t, matching the Vulkan handle ABI
 * on 64-bit targets (the only supported configuration).
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_vk Vulkan
 * @ingroup sr_c_weaver
 * @brief Vulkan weaver creation, texture binding, and state setup.
 * @{
 */

#ifndef SR_VK_H
#define SR_VK_H

#include "sr_types.h"

/* Do NOT include Vulkan headers -- define our own opaque typedefs. */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Vulkan handle aliases (64-bit ABI)                                  */
/* ------------------------------------------------------------------ */

/* Vulkan has two handle categories and they do NOT have the same width on
 * every target:
 *
 *   - Dispatchable     (VkInstance, VkPhysicalDevice, VkDevice, VkQueue,
 *                       VkCommandBuffer) -- always a pointer.
 *   - Non-dispatchable (everything else: VkCommandPool, VkImageView,
 *                       VkFramebuffer, VkBuffer, ...) -- pointer-sized on
 *                       64-bit, but a plain uint64_t on 32-bit.
 *
 * @warning @ref SrVkCommandPool is typed @c void* below, but @c VkCommandPool
 *          is **non-dispatchable** and therefore belongs with the @c uint64_t
 *          group. This is currently harmless and deliberately left alone:
 *          the root CMakeLists builds Vulkan for 64-bit only, where @c void*
 *          and @c uint64_t are the same width, and this header is byte-shared
 *          with another in-flight branch -- changing it here would create two
 *          spellings of one shipping struct. Because
 *          @ref SrWeaverCreateInfoVulkan is shipped ABI, changing this typedef
 *          is an ABI break; a 32-bit Vulkan target instead needs a new
 *          create-info structure (a new @c sType, or one chained through
 *          @c pNext) that carries the command pool as @c uint64_t.
 */

/** @brief Opaque alias for a Vulkan @c VkDevice (dispatchable handle). */
typedef void*    SrVkDevice;
/** @brief Opaque alias for a Vulkan @c VkPhysicalDevice (dispatchable handle). */
typedef void*    SrVkPhysicalDevice;
/** @brief Opaque alias for a Vulkan @c VkQueue (dispatchable handle). */
typedef void*    SrVkQueue;
/** @brief Opaque alias for a Vulkan @c VkCommandPool (non-dispatchable handle;
 *         see the 32-bit warning above). */
typedef void*    SrVkCommandPool;
/** @brief Opaque alias for a Vulkan @c VkCommandBuffer (dispatchable handle). */
typedef void*    SrVkCommandBuffer;

/** @brief Opaque alias for a Vulkan @c VkImageView (non-dispatchable handle). */
typedef uint64_t SrVkImageView;
/** @brief Opaque alias for a Vulkan @c VkFramebuffer (non-dispatchable handle). */
typedef uint64_t SrVkFramebuffer;

/** @brief Alias for a Vulkan @c VkFormat enumerant (a 32-bit enum). */
typedef int32_t  SrVkFormat;

/* ------------------------------------------------------------------ */
/* Create-info structure                                               */
/* ------------------------------------------------------------------ */

/**
 * @struct SrWeaverCreateInfoVulkan
 * @brief Parameters for creating a Vulkan backed weaver.
 *
 * Pass this structure to @ref srCreateWeaverVulkan. In C++ the @c sType
 * field defaults to @ref SR_TYPE_WEAVER_CREATE_INFO_VULKAN via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, for example, 
 * @code SrWeaverCreateInfoVulkan ci = SrWeaverCreateInfoVulkan(.device = dev, .physicalDevice = phys, .graphicsQueue = q, .commandPool = pool); @endcode
 *
 * Unlike the DX12/GL create-infos, this structure carries the four Vulkan
 * objects because the underlying weaver needs them at construction time.
 * The caller is responsible for keeping all handles alive for the entire
 * lifetime of the weaver.
 */
typedef struct SrWeaverCreateInfoVulkan {
#ifdef __cplusplus
    SrStructureType       sType          = SR_TYPE_WEAVER_CREATE_INFO_VULKAN; /**< @ref SR_TYPE_WEAVER_CREATE_INFO_VULKAN. */
    const void*           pNext          = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    SrVkDevice            device         = nullptr; /**< The Vulkan device used for resource creation. */
    SrVkPhysicalDevice    physicalDevice = nullptr; /**< The Vulkan physical device. */
    SrVkQueue             graphicsQueue  = nullptr; /**< A graphics-capable Vulkan queue. */
    SrVkCommandPool       commandPool    = nullptr; /**< A command pool on the graphics queue family. */
    SrNativeWindowHandle  window         = 0;       /**< Target window handle, or 0 for windowless
                                                         (texture-in / weave-out). Used only for
                                                         display geometry / window tracking. */
#else
    SrStructureType       sType;
    const void*           pNext;
    SrVkDevice            device;
    SrVkPhysicalDevice    physicalDevice;
    SrVkQueue             graphicsQueue;
    SrVkCommandPool       commandPool;
    SrNativeWindowHandle  window;
#endif
} SrWeaverCreateInfoVulkan;

#if !defined(__cplusplus)
/**
 * @def SrWeaverCreateInfoVulkan
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverCreateInfoVulkan with @c sType pre-filled and the
 *        remaining fields zero/null-defaulted. C-only; C++ uses the
 *        in-class member defaults instead.
 */
#define SrWeaverCreateInfoVulkan(...)                            \
    (SrWeaverCreateInfoVulkan){                                  \
        .sType          = SR_TYPE_WEAVER_CREATE_INFO_VULKAN,     \
        .pNext          = NULL,                                  \
        .device         = NULL,                                  \
        .physicalDevice = NULL,                                  \
        .graphicsQueue  = NULL,                                  \
        .commandPool    = NULL,                                  \
        .window         = 0,                                     \
        __VA_ARGS__                                              \
    }
#endif

/* ------------------------------------------------------------------ */
/* Weaver creation                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a weaver backed by a Vulkan device.
 *
 * On success, a new @ref SrWeaver handle is written to @p pWeaver. The
 * weaver must be destroyed with @ref srDestroyWeaver when no longer needed.
 *
 * @warning **Creation submits work to @c graphicsQueue and blocks on it.**
 *          Uploading the correction textures and the vertex buffers submits a
 *          transient command buffer allocated from @c commandPool and then
 *          calls @c vkQueueWaitIdle on the very queue you passed in. So this
 *          call is a synchronous GPU stall, and the queue must not be in
 *          concurrent use from another thread while it runs. Create weavers
 *          during setup, not mid-frame.
 *
 * @note    A @c vkQueueWaitIdle on that same queue can also occur later, from
 *          inside @ref srWeaverWeave, whenever the pixel stamp changes or the
 *          correction textures are reloaded. It is rare, but it is not a
 *          creation-only cost.
 *
 * @note    The weaver keeps at most 8 frames in flight.
 *
 * @param inst        A valid instance handle.
 * @param pCreateInfo Pointer to a @ref SrWeaverCreateInfoVulkan structure.
 * @param pWeaver     Pointer that receives the new weaver handle on success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p inst is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or @p pWeaver
 *         is @c NULL, if @c sType is wrong, or if any of @c device,
 *         @c physicalDevice, @c graphicsQueue or @c commandPool is @c NULL.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the runtime was built
 *         without Vulkan support (for example, on an unsupported platform), or if the
 *         Vulkan weaver library or the Vulkan loader (@c vulkan-1.dll on
 *         Windows) cannot be loaded on this machine. This is the intended
 *         backend capability probe: it is not a fault.
 * @return @ref SR_ERROR_RUNTIME_FAILURE if the underlying weaver could not be
 *         created.
 *
 * @see srDestroyWeaver
 */
SrResult SR_CALL srCreateWeaverVulkan(SrInstance                        inst,
                                      const SrWeaverCreateInfoVulkan*   pCreateInfo,
                                      SrWeaver*                         pWeaver);

/* ------------------------------------------------------------------ */
/* Texture binding                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Bind a stereo input image view for the Vulkan weaver.
 *
 * The image view should reference a texture containing the left and right
 * views in a side-by-side layout. The weaver samples from it during the
 * next call to @ref srWeaverWeave.
 *
 * @param weaver     A valid weaver handle created with @ref srCreateWeaverVulkan.
 * @param imageView  A @ref SrVkImageView (Vulkan @c VkImageView) of the source texture.
 * @param width      Width of the texture in pixels.
 * @param height     Height of the texture in pixels.
 * @param format     The @ref SrVkFormat (Vulkan @c VkFormat) of the texture.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Vulkan weaver.
 */
SrResult SR_CALL srWeaverSetInputTextureVulkan(SrWeaver       weaver,
                                               SrVkImageView   imageView,
                                               int32_t         width,
                                               int32_t         height,
                                               SrVkFormat      format);

/* ------------------------------------------------------------------ */
/* Output framebuffer                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the framebuffer that the Vulkan weaver renders into.
 *
 * @warning Passing 0 **clears** the binding; it does not "keep the previous
 *          framebuffer". The handle is stored unconditionally, so 0 means
 *          *"I have already begun a render pass on the command buffer"* -- the
 *          weaver then emits neither @c vkCmdBeginRenderPass nor
 *          @c vkCmdEndRenderPass and records into the pass you opened. Calling
 *          this with 0 to mean "unchanged" silently drops you into that mode.
 *
 * @note    When a framebuffer *is* set, its color attachment must be in
 *          @c VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, the render pass must be
 *          compatible with the weaver's, and it must have no depth attachment
 *          and no additional subpasses.
 *
 * @param weaver       A valid weaver handle created with @ref srCreateWeaverVulkan.
 * @param framebuffer  A @ref SrVkFramebuffer (Vulkan @c VkFramebuffer), or 0 if a
 *                     render pass has already been started on the command buffer.
 * @param width        Width of the framebuffer in pixels.
 * @param height       Height of the framebuffer in pixels.
 * @param format       The @ref SrVkFormat (Vulkan @c VkFormat) of the framebuffer's
 *                     colour attachment.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Vulkan weaver.
 */
SrResult SR_CALL srWeaverSetOutputFrameBufferVulkan(SrWeaver         weaver,
                                                    SrVkFramebuffer   framebuffer,
                                                    int32_t           width,
                                                    int32_t           height,
                                                    SrVkFormat        format);

/* ------------------------------------------------------------------ */
/* Command buffer                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the command buffer into which the weaver records its
 *        interlacing commands.
 *
 * The command buffer must be in the recording state when passed and must
 * remain valid until after @ref srWeaverWeave returns. This must be
 * called at least once before @ref srWeaverWeave.
 *
 * @param weaver         A valid weaver handle created with @ref srCreateWeaverVulkan.
 * @param commandBuffer  A @ref SrVkCommandBuffer (Vulkan @c VkCommandBuffer) in the
 *                       recording state.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Vulkan weaver.
 */
SrResult SR_CALL srWeaverSetCommandBufferVulkan(SrWeaver          weaver,
                                                SrVkCommandBuffer  commandBuffer);

/* ------------------------------------------------------------------ */
/* Viewport                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the viewport for the Vulkan weaver's interlacing pass.
 *
 * Parameters are the pixel bounds of the viewport rectangle.
 *
 * @warning **This takes EDGES, where @ref srWeaverSetViewportDX12 takes
 *          EXTENTS.** Here the four values are
 *          @c (left,@ @c top,@ @c right,@ @c bottom) as @c int32_t; the DX12 call is
 *          @c (x,@ @c y,@ @c width,@ @c height,@ @c minDepth,@ @c maxDepth) as
 *          @c float. Porting a DX12 call site by passing width and height
 *          here compiles cleanly and weaves the wrong rectangle. Note the
 *          *scissor* setters do agree -- both are edges -- so the difference is
 *          specific to the viewport. Depth range is fixed at 0..1 for Vulkan.
 *
 * @param weaver  A valid weaver handle created with @ref srCreateWeaverVulkan.
 * @param left    Left edge of the viewport (inclusive).
 * @param top     Top edge of the viewport (inclusive).
 * @param right   Right edge of the viewport (exclusive).
 * @param bottom  Bottom edge of the viewport (exclusive).
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Vulkan weaver.
 *
 * @note Must be called at least once before @ref srWeaverWeave.
 */
SrResult SR_CALL srWeaverSetViewportVulkan(SrWeaver weaver,
                                           int32_t  left,
                                           int32_t  top,
                                           int32_t  right,
                                           int32_t  bottom);

/* ------------------------------------------------------------------ */
/* Scissor rectangle                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the scissor rectangle for the Vulkan weaver's interlacing pass.
 *
 * @param weaver  A valid weaver handle created with @ref srCreateWeaverVulkan.
 * @param left    Left edge of the scissor rectangle (inclusive).
 * @param top     Top edge of the scissor rectangle (inclusive).
 * @param right   Right edge of the scissor rectangle (exclusive).
 * @param bottom  Bottom edge of the scissor rectangle (exclusive).
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetScissorRectVulkan(SrWeaver weaver,
                                              int32_t  left,
                                              int32_t  top,
                                              int32_t  right,
                                              int32_t  bottom);

/* ------------------------------------------------------------------ */
/* Late latching                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Tell the Vulkan weaver that the woven frame has been submitted.
 *
 * Call this immediately after @c vkQueueSubmit of the command buffer that
 * carries the @ref srWeaverWeave recording, passing **the same queue** it was
 * submitted on. The weaver inserts a fence there to track how many frames are
 * in flight, which is what lets it re-sample the predicted eye positions into
 * frames that are queued but not yet executed by the GPU.
 *
 * The per-frame sequence is therefore:
 * @code
 *   srWeaverWeave(weaver);
 *   vkQueueSubmit(queue, ...);
 *   srWeaverWeaveSubmittedVulkan(weaver, queue);
 * @endcode
 *
 * @warning **Late latching does nothing unless this is called.** Enabling it
 *          via @ref srWeaverEnableLateLatching and then omitting this call
 *          leaves the weaver unable to tell a submitted frame from an
 *          unsubmitted one, so it silently declines to latch and every frame
 *          weaves with the pose sampled at record time. There is no error: the
 *          feature reports enabled and simply never runs. If you are not going
 *          to call this, leave late latching off, so nothing downstream stands
 *          down a latency predictor in favour of a latch that never happens.
 *
 * @note Calling @ref srWeaverWeave twice without this call in between degrades
 *       that frame to non-late-latched weaving rather than failing.
 *
 * @param weaver  A valid weaver handle created with @ref srCreateWeaverVulkan.
 * @param queue   The @ref SrVkQueue (Vulkan @c VkQueue) the weave command
 *                buffer was submitted on.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Vulkan weaver,
 *         or if @p queue is @c NULL.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the runtime predates this call
 *         (on Linux, runtimes up to 1.39.0 rc2 did not expose it).
 *         Treat that as "late latching is not available here", not as a fault.
 *
 * @see srWeaverEnableLateLatching
 */
SrResult SR_CALL srWeaverWeaveSubmittedVulkan(SrWeaver  weaver,
                                              SrVkQueue queue);

/* ------------------------------------------------------------------ */
/* 2D layer compose (ST-5801 / ST-5792)                                */
/* ------------------------------------------------------------------ */

/** @brief @c VK_FORMAT_R8G8B8A8_UNORM, a @p viewFormat accepted by @ref srWeaverSetComposeInputsVulkan. */
#define SR_VK_FORMAT_R8G8B8A8_UNORM 37
/** @brief @c VK_FORMAT_R8G8B8A8_SRGB. */
#define SR_VK_FORMAT_R8G8B8A8_SRGB  43
/** @brief @c VK_FORMAT_B8G8R8A8_UNORM. */
#define SR_VK_FORMAT_B8G8R8A8_UNORM 44
/** @brief @c VK_FORMAT_B8G8R8A8_SRGB. */
#define SR_VK_FORMAT_B8G8R8A8_SRGB  50

/**
 * @brief Hand the Vulkan weaver this frame's 2D layer to composite.
 *
 * The Vulkan counterpart of @ref srWeaverSetComposeInputsDX11, with the same
 * contract.  Has an effect only while @ref srWeaverSetComposeOrder is set to
 * something other than @ref SR_COMPOSE_ORDER_NONE. The compose rule is
 * documented at @ref srWeaverSetComposeOrder as follows:
 * @code out = layer.rgb + (1 - layer.a) * encode(weave(L, R)) @endcode
 * with anti-crosstalk included in @c weave.
 *
 * @par Layer contract
 *  - The same size as the weaver's viewport (@ref srWeaverSetViewportVulkan
 *    as it is when @ref srWeaverWeave runs); image texel (0,0) lands on the
 *    viewport's top-left pixel (Vulkan images are top-left natively).  The
 *    weaver takes the layer's size from the viewport: Vulkan cannot tell an
 *    image view's extent, so the size is part of the contract rather than a
 *    parameter. Pixels outside the layer get no 2D content.
 *  - A 2D image view of an RGBA8 or BGRA8 image; @p viewFormat is the
 *    view's format: @c VK_FORMAT_R8G8B8A8_UNORM, @c VK_FORMAT_B8G8R8A8_UNORM
 *    or the matching @c _SRGB format. With an @c _SRGB view the sampler
 *    decodes, and the weaver accounts for it; the stored values are the
 *    same either way. The image must have been created with
 *    @c VK_IMAGE_USAGE_SAMPLED_BIT.
 *  - Premultiplied alpha.
 *  - Values are encoded sRGB, that is, exactly what would be written to an
 *    8-bit swapchain image. The weaver blends them in encoded space, and an
 *    opaque texel reaches the output unchanged in each of the three output
 *    modes the weaver detects at weave time:
 *    - shader-converted (@ref srWeaverSetShaderSRGBConversion write on):
 *      the weave is encoded with the IEC sRGB curve, blended, and decoded with it;
 *    - hardware-sRGB target (the output format passed to
 *      @ref srWeaverSetOutputFrameBufferVulkan is an @c _SRGB format): the
 *      same through the true sRGB curve;
 *    - plain encoded target (a @c _UNORM output with both conversions off):
 *      no curve at all, the layer is blended directly over the woven values,
 *      which matches painting it after @ref srWeaverWeave.
 *  - Text antialiasing must be grayscale. Subpixel (ClearType-style)
 *    antialiasing assumes a subpixel layout that the lens rearranges, and
 *    its per-channel coverage cannot be expressed in one alpha.
 *  - Rendered for the same frame as the input views passed to
 *    @ref srWeaverSetInputTextureVulkan.
 *  - Alpha marks where 2D covers the output: 1 = 2D only, 0 = woven 3D
 *    only.  A transparent "hole" over a 3D canvas is simply alpha 0.
 *
 * @par What the weaver does with the layer
 * As for @ref srWeaverSetComposeInputsDX11: while tracking, each output
 * subpixel shows the layer averaged over a box one lens period wide,
 * centred on that subpixel, and extended along the slanted lens over one
 * colour cycle, in linear light; @ref srWeaverSetComposeFilterStrength
 * trades that filter against sharpness. Without tracking the layer is
 * composited unfiltered.  For QA, @c [Weaver] @c compose_filter in
 * @c sr_config.ini selects @c subpixel (default), @c lenslet or @c off.
 *
 * @par Synchronisation and lifetime
 * The inputs apply to the NEXT @ref srWeaverWeave only: a frame that does
 * not call this function again is woven with no layer. Calling it twice
 * before a weave replaces the earlier inputs. The weaver records reads of
 * the layer into the command buffer set with
 * @ref srWeaverSetCommandBufferVulkan: the image must be in
 * @c VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL when that command buffer
 * executes, with its writes made visible to fragment-shader reads, and it
 * must stay alive until the command buffer has completed. The weaver does
 * not take ownership of the view.
 *
 * @param weaver        A valid weaver handle created with
 *                      @ref srCreateWeaverVulkan.
 * @param layer2D       This frame's 2D layer (a @c VkImageView), or 0 for none.
 * @param viewFormat    The @c VkFormat of @p layer2D, a 32-bit enum (ignored
 *                      when @p layer2D is 0).
 * @param zoneCoverage  Reserved for a future version (ST-5800); must be 0.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p weaver is not a Vulkan
 *         weaver, if @p zoneCoverage is not 0, or if @p layer2D is not 0
 *         and @p viewFormat is not one of the four formats above.
 * @return @ref SR_ERROR_FEATURE_NOT_SUPPORTED if this weaver cannot
 *         composite a 2D layer (paint it after @ref srWeaverWeave instead).
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function. An application should then paint its
 *         2D layer after @ref srWeaverWeave, as before.
 *
 * @code
 * srWeaverSetComposeOrder(weaver, SR_COMPOSE_ORDER_2D_OVER);   // once
 * // every frame:
 * srWeaverSetInputTextureVulkan(weaver, viewsView, w, h, VK_FORMAT_R8G8B8A8_UNORM);
 * srWeaverSetComposeInputsVulkan(weaver, layerView, VK_FORMAT_R8G8B8A8_UNORM, 0);
 * srWeaverWeave(weaver);
 * @endcode
 *
 * @see srWeaverSetComposeOrder
 * @see srWeaverSetComposeLayerUnchanged
 * @see srWeaverSetComposeFilterStrength
 * @see srWeaverSetComposeInputsGL
 */
SrResult SR_CALL srWeaverSetComposeInputsVulkan(SrWeaver      weaver,
                                                SrVkImageView layer2D,
                                                SrVkFormat    viewFormat,
                                                SrVkImageView zoneCoverage);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_vk */

#endif /* SR_VK_H */
