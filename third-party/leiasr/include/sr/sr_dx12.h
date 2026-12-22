/**
 * @file sr_dx12.h
 * @brief Direct3D 12 weaver creation, texture binding, and state setup.
 *
 * This extension header provides functions to create and configure a
 * weaver backed by a Direct3D 12 device.  Once the weaver handle is
 * obtained through @ref srCreateWeaverDX12, all common weaver
 * operations declared in @ref sr_weaver.h are available.
 *
 * The D3D12 weaver records its interlacing commands into an
 * application-provided command list. The caller is responsible for
 * submitting and synchronising that command list.
 *
 * @note This header includes @c <d3d12.h>. It is only meaningful on
 * Windows and should not be included on other platforms.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_dx12 Direct3D 12
 * @ingroup sr_c_weaver
 * @brief Direct3D 12 weaver creation, texture binding, and state setup.
 * @{
 */

#ifndef SR_DX12_H
#define SR_DX12_H
#include <stdint.h>

#include "sr_types.h"
#include <d3d12.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Create-info structure                                               */
/* ------------------------------------------------------------------ */

/**
 * @struct SrWeaverCreateInfoDX12
 * @brief Parameters for creating a Direct3D 12 backed weaver.
 *
 * Pass this structure to @ref srCreateWeaverDX12. In C++ the @c sType
 * field defaults to @ref SR_TYPE_WEAVER_CREATE_INFO_DX12 via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, for example, 
 * @code SrWeaverCreateInfoDX12 ci = SrWeaverCreateInfoDX12(.d3d12Device = dev, .window = hwnd); @endcode
 *
 * The caller is responsible for keeping the D3D12 device alive for the
 * entire lifetime of the weaver.
 */
typedef struct SrWeaverCreateInfoDX12 {
#ifdef __cplusplus
    SrStructureType       sType       = SR_TYPE_WEAVER_CREATE_INFO_DX12; /**< @ref SR_TYPE_WEAVER_CREATE_INFO_DX12. */
    const void*           pNext       = nullptr; /**< Pointer to an extension structure, or @c NULL. */
    ID3D12Device*         d3d12Device = nullptr; /**< The D3D12 device used for resource creation and
                                                      pipeline setup. */
    SrNativeWindowHandle  window      = 0;       /**< Target window handle. The weaver uses this to
                                                      determine display geometry and track window
                                                      position changes. */
#else
    SrStructureType       sType;
    const void*           pNext;
    ID3D12Device*         d3d12Device;
    SrNativeWindowHandle  window;
#endif
} SrWeaverCreateInfoDX12;

#if !defined(__cplusplus)
/**
 * @def SrWeaverCreateInfoDX12
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrWeaverCreateInfoDX12 with @c sType pre-filled and the
 *        remaining fields zero/null-defaulted. C-only; C++ uses the
 *        in-class member defaults instead.
 */
#define SrWeaverCreateInfoDX12(...)                            \
    (SrWeaverCreateInfoDX12){                                  \
        .sType       = SR_TYPE_WEAVER_CREATE_INFO_DX12,        \
        .pNext       = NULL,                                   \
        .d3d12Device = NULL,                                   \
        .window      = 0,                                      \
        __VA_ARGS__                                            \
    }
#endif

/* ------------------------------------------------------------------ */
/* Weaver creation                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a weaver backed by a Direct3D 12 device.
 *
 * On success, a new @ref SrWeaver handle is written to @p pWeaver.
 * The weaver must be destroyed with @ref srDestroyWeaver when no
 * longer needed.
 *
 * @param inst        A valid instance handle.
 * @param pCreateInfo Pointer to a @ref SrWeaverCreateInfoDX12 structure
 *                    describing the D3D12 resources.
 * @param pWeaver     Pointer that receives the new weaver handle on
 *                    success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p inst is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or
 *         @p pWeaver is @c NULL, or if required fields are missing.
 * @return @ref SR_ERROR_RUNTIME_FAILURE if the D3D12 device is
 *         incompatible or could not be initialised.
 *
 * @see srDestroyWeaver
 */
SrResult SR_CALL srCreateWeaverDX12(SrInstance                     inst,
                                    const SrWeaverCreateInfoDX12*  pCreateInfo,
                                    SrWeaver*                      pWeaver);

/* ------------------------------------------------------------------ */
/* Texture binding                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Bind a stereo input texture for the D3D12 weaver.
 *
 * The texture resource should contain the left and right views in a
 * side-by-side layout.  The weaver will sample from this resource
 * during the next call to @ref srWeaverWeave.
 *
 * @param weaver      A valid weaver handle created with
 *                    @ref srCreateWeaverDX12.
 * @param texture     A @c ID3D12Resource pointer referencing the
 *                    stereo source texture.
 * @param width       Width of the texture in pixels.
 * @param height      Height of the texture in pixels.
 * @param dxgiFormat  The @c DXGI_FORMAT of the texture, passed as
 *                    @c int32_t to avoid pulling in additional headers.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p texture is @c NULL
 *         or dimensions are non-positive.
 */
SrResult SR_CALL srWeaverSetInputTextureDX12(SrWeaver        weaver,
                                             ID3D12Resource* texture,
                                             int32_t         width,
                                             int32_t         height,
                                             int32_t         dxgiFormat);

/* ------------------------------------------------------------------ */
/* Output format                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the DXGI format of the render target that the weaver
 *        writes to.
 *
 * This must match the format of the render target that is bound when
 * @ref srWeaverWeave is called. If not set explicitly, the weaver
 * infers the format from the input texture.
 *
 * @param weaver      A valid weaver handle created with
 *                    @ref srCreateWeaverDX12.
 * @param dxgiFormat  The @c DXGI_FORMAT of the output render target,
 *                    passed as @c int32_t.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetOutputFormatDX12(SrWeaver weaver,
                                             int32_t  dxgiFormat);

/* ------------------------------------------------------------------ */
/* Command list                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the graphics command list into which the weaver records
 *        its interlacing commands.
 *
 * The command list must be in the recording state when passed to this
 * function and must remain valid until after @ref srWeaverWeave
 * returns. The caller is responsible for closing and submitting the
 * command list to the appropriate command queue.
 *
 * This function must be called at least once before
 * @ref srWeaverWeave.
 *
 * @param weaver       A valid weaver handle created with
 *                     @ref srCreateWeaverDX12.
 * @param commandList  A @c ID3D12GraphicsCommandList in the recording
 *                     state.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p commandList is
 *         @c NULL.
 */
SrResult SR_CALL srWeaverSetCommandListDX12(SrWeaver                    weaver,
                                            ID3D12GraphicsCommandList*  commandList);

/* ------------------------------------------------------------------ */
/* Viewport                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the viewport for the D3D12 weaver's interlacing pass.
 *
 * The viewport defines the region of the render target that the
 * weaver will write to. Parameters correspond to the fields of
 * @c D3D12_VIEWPORT.
 *
 * @warning **This takes EXTENTS, where @ref srWeaverSetViewportVulkan takes
 *          EDGES.**  Here the values are @c (x,@ @c y,@ @c width,@ @c height)
 *          plus a depth range, as @c float; the Vulkan call is
 *          @c (left,@ @c top,@ @c right,@ @c bottom) as @c int32_t with no depth
 *          range. Porting a call site between the two backends by copying the
 *          four numbers across compiles cleanly and weaves the wrong
 *          rectangle. The *scissor* setters do agree -- both are edges.
 *
 * @param weaver    A valid weaver handle created with
 *                  @ref srCreateWeaverDX12.
 * @param x         Top-left X coordinate of the viewport in pixels.
 * @param y         Top-left Y coordinate of the viewport in pixels.
 * @param w         Width of the viewport in pixels.
 * @param h         Height of the viewport in pixels.
 * @param minDepth  Minimum depth of the viewport (typically 0.0).
 * @param maxDepth  Maximum depth of the viewport (typically 1.0).
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetViewportDX12(SrWeaver weaver,
                                         float    x,
                                         float    y,
                                         float    w,
                                         float    h,
                                         float    minDepth,
                                         float    maxDepth);

/* ------------------------------------------------------------------ */
/* Scissor rectangle                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the scissor rectangle for the D3D12 weaver's
 *        interlacing pass.
 *
 * Pixels outside the scissor rectangle are not written. Parameters
 * correspond to the fields of @c D3D12_RECT.
 *
 * @param weaver  A valid weaver handle created with
 *                @ref srCreateWeaverDX12.
 * @param left    Left edge of the scissor rectangle (inclusive).
 * @param top     Top edge of the scissor rectangle (inclusive).
 * @param right   Right edge of the scissor rectangle (exclusive).
 * @param bottom  Bottom edge of the scissor rectangle (exclusive).
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p weaver is invalid.
 */
SrResult SR_CALL srWeaverSetScissorRectDX12(SrWeaver weaver,
                                            int32_t  left,
                                            int32_t  top,
                                            int32_t  right,
                                            int32_t  bottom);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_dx12 */

#endif /* SR_DX12_H */
