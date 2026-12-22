/**
 * @file sr_loader.h
 * @brief Loader dispatch table and advanced loader utilities.
 *
 * This header exposes the internal dispatch table that the static loader
 * populates at runtime, plus utility functions for manual library loading
 * and extension function discovery.
 *
 * **Most applications should include @ref sr.h instead.**  This header is
 * intended for language-binding generators, custom loader implementations,
 * and tools that need direct access to the function-pointer table.
 *
 * @section loader_arch Architecture
 *
 * The Leia SDK API uses a split-library design:
 *
 *  - **Loader** (this library/static archive): linked by the application
 *    at build time. It contains thin trampoline functions that forward calls
 *    through the dispatch table.
 *  - **Runtime** (shared library discovered at run time): implements the
 *    actual API. The loader discovers and loads the runtime during the
 *    first API call, negotiates versions, and fills the dispatch table.
 *
 * @section loader_compat Forward Compatibility
 *
 * New function-pointer slots are **always appended** to the end of
 * @ref SrDispatchTable. When the loader calls into the runtime it passes
 * @c table_size_bytes so that an older loader can safely work with a newer
 * runtime (the runtime only fills slots the loader has room for) and a
 * newer loader can detect missing slots in an older runtime (NULL pointers).
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_loader Loader
 * @ingroup sr_c_api
 * @brief Loader dispatch table and advanced loader utilities.
 * @{
 */

#ifndef SR_LOADER_H
#define SR_LOADER_H
#include <stdint.h>

#include "sr_types.h"
#include "sr_instance.h"
#include "sr_display.h"
#include "sr_eye_tracker.h"
#include "sr_hand_tracker.h"
#include "sr_gesture.h"
#include "sr_weaver.h"
#include "sr_lens.h"
#include "sr_system.h"
#include "sr_log.h"
#include "sr_entitlement.h"
#include "sr_gl.h"
#include "sr_vk.h"
#include "sr_metal.h"
#ifdef _WIN32
#include "sr_dx11.h"
#include "sr_dx12.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Dispatch table                                                      */
/* ------------------------------------------------------------------ */

/**
 * @struct SrDispatchTable
 * @brief Function dispatch table populated by the runtime.
 *
 * The static loader resolves the runtime shared library and calls the
 * @c srGetDispatchTable bootstrap symbol to fill this table. Each slot
 * is a function pointer corresponding to a public API function. A
 * @c NULL slot indicates that the loaded runtime does not support that
 * particular function (either because the runtime is older than the
 * loader, or because the feature is not available on the current
 * platform).
 *
 * New entries are **always appended at the end**. Old loaders pass a
 * smaller @c table_size_bytes, so the runtime only fills slots the
 * loader knows about. This guarantees forward and backward
 * compatibility between loader and runtime versions.
 *
 * @warning ABI INVARIANT --- DO NOT BREAK. Once a slot has shipped, the
 *          order and the semantic meaning of every slot are frozen for
 *          the lifetime of major version 1.  Within v1 there is to be:
 *            - no reordering of slots,
 *            - no removal of slots,
 *            - no repurposing of a slot for a different function,
 *            - no change to a slot's signature or behaviour.
 *          A function that is retired stays as a permanently-reserved
 *          slot (point it at a stub if needed); it is never deleted and
 *          its position is never reused. New functionality is only ever
 *          added by appending a new slot. "Cleaning up" this table by
 *          compacting or reordering it silently breaks every already-
 *          shipped application -- the layout *is* the ABI.
 *
 * @note DX11/DX12 dispatch-table slots are inside @c \#ifdef _WIN32
 *       because they reference DirectX types. On non-Windows platforms
 *       these slots do not exist in the struct and the corresponding
 *       loader trampolines are not compiled.
 */
typedef struct SrDispatchTable {
    /* ---- Instance ------------------------------------------------- */

    /** @brief @ref srCreateInstance trampoline target. */
    SrResult (SR_CALL *pfnCreateInstance)(const SrInstanceCreateInfo* pCreateInfo, SrInstance* pInstance);

    /** @brief @ref srDestroyInstance trampoline target. */
    SrResult (SR_CALL *pfnDestroyInstance)(SrInstance instance);

    /** @brief @ref srInitialize trampoline target. */
    SrResult (SR_CALL *pfnInitialize)(SrInstance instance);

    /** @brief @ref srGetRuntimeVersion trampoline target. */
    SrResult (SR_CALL *pfnGetRuntimeVersion)(SrInstance instance, char* pBuffer, uint32_t bufferSize);

    /* ---- Display -------------------------------------------------- */

    /** @brief @ref srCreateDisplay trampoline target. */
    SrResult (SR_CALL *pfnCreateDisplay)(SrInstance instance, const SrDisplayCreateInfo* pCreateInfo, SrDisplay* pDisplay);

    /** @brief @ref srDestroyDisplay trampoline target. */
    SrResult (SR_CALL *pfnDestroyDisplay)(SrDisplay display);

    /** @brief @ref srDisplayGetResolution trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetResolution)(SrDisplay display, int32_t* pWidth, int32_t* pHeight);

    /** @brief @ref srDisplayGetPhysicalResolution trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetPhysicalResolution)(SrDisplay display, int32_t* pWidth, int32_t* pHeight);

    /** @brief @ref srDisplayGetPhysicalSize trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetPhysicalSize)(SrDisplay display, float* pWidthCm, float* pHeightCm);

    /** @brief @ref srDisplayGetDotPitch trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetDotPitch)(SrDisplay display, float* pDotPitchCm);

    /** @brief @ref srDisplayGetLocation trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetLocation)(SrDisplay display, SrRecti* pRect);

    /** @brief @ref srDisplayGetRecommendedTextureSize trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetRecommendedTextureSize)(SrDisplay display, int32_t* pWidth, int32_t* pHeight);

    /** @brief @ref srDisplayGetDefaultViewingPosition trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetDefaultViewingPosition)(SrDisplay display, float* pXMm, float* pYMm, float* pZMm);

    /** @brief @ref srDisplayIsValid trampoline target. */
    SrResult (SR_CALL *pfnDisplayIsValid)(SrDisplay display, SrBool32* pValid);


    /* ---- Eye Tracker ---------------------------------------------- */

    /** @brief @ref srCreateEyeTracker trampoline target. */
    SrResult (SR_CALL *pfnCreateEyeTracker)(SrInstance instance, const SrEyeTrackerCreateInfo* pCreateInfo, SrEyeTracker* pTracker);

    /** @brief @ref srDestroyEyeTracker trampoline target. */
    SrResult (SR_CALL *pfnDestroyEyeTracker)(SrEyeTracker tracker);

    /** @brief @ref srEyeTrackerPredict trampoline target. */
    SrResult (SR_CALL *pfnEyeTrackerPredict)(SrEyeTracker tracker, uint64_t latencyUs, SrEyePair* pEyePair);

    /** @brief @ref srEyeTrackerAddCallback trampoline target. */
    SrResult (SR_CALL *pfnEyeTrackerAddCallback)(SrEyeTracker tracker, PFN_srEyePairCallback callback, void* userData);

    /** @brief @ref srEyeTrackerRemoveCallback trampoline target. */
    SrResult (SR_CALL *pfnEyeTrackerRemoveCallback)(SrEyeTracker tracker, PFN_srEyePairCallback callback, void* userData);

    /* ---- Hand Tracker --------------------------------------------- */

    /** @brief @ref srCreateHandTracker trampoline target. */
    SrResult (SR_CALL *pfnCreateHandTracker)(SrInstance instance, const SrHandTrackerCreateInfo* pCreateInfo, SrHandTracker* pTracker);

    /** @brief @ref srDestroyHandTracker trampoline target. */
    SrResult (SR_CALL *pfnDestroyHandTracker)(SrHandTracker tracker);

    /** @brief @ref srHandTrackerAddCallback trampoline target. */
    SrResult (SR_CALL *pfnHandTrackerAddCallback)(SrHandTracker tracker, PFN_srHandPoseCallback callback, void* userData);

    /** @brief @ref srHandTrackerRemoveCallback trampoline target. */
    SrResult (SR_CALL *pfnHandTrackerRemoveCallback)(SrHandTracker tracker, PFN_srHandPoseCallback callback, void* userData);

    /* ---- Gesture Recognizer --------------------------------------- */

    /** @brief @ref srCreateGestureRecognizer trampoline target. */
    SrResult (SR_CALL *pfnCreateGestureRecognizer)(SrInstance instance, const SrGestureRecognizerCreateInfo* pCreateInfo, SrGestureRecognizer* pRecognizer);

    /** @brief @ref srDestroyGestureRecognizer trampoline target. */
    SrResult (SR_CALL *pfnDestroyGestureRecognizer)(SrGestureRecognizer recognizer);

    /** @brief @ref srGestureRecognizerPredict trampoline target. */
    SrResult (SR_CALL *pfnGestureRecognizerPredict)(SrGestureRecognizer recognizer, const SrHandPose* pHandPose, SrGestureData* pResult);

    /* ---- Weaver --------------------------------------------------- */

    /** @brief @ref srDestroyWeaver trampoline target. */
    SrResult (SR_CALL *pfnDestroyWeaver)(SrWeaver weaver);

    /** @brief @ref srWeaverWeave trampoline target. */
    SrResult (SR_CALL *pfnWeaverWeave)(SrWeaver weaver);

    /** @brief @ref srWeaverSetWindowHandle trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetWindowHandle)(SrWeaver weaver, SrNativeWindowHandle window);

    /** @brief @ref srWeaverSetLatency trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetLatency)(SrWeaver weaver, uint64_t latencyUs);

    /** @brief @ref srWeaverGetLatency trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetLatency)(SrWeaver weaver, uint64_t* pLatencyUs);

    /** @brief @ref srWeaverSetLatencyInFrames trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetLatencyInFrames)(SrWeaver weaver, uint64_t frames);

    /** @brief @ref srWeaverEnableLateLatching trampoline target. */
    SrResult (SR_CALL *pfnWeaverEnableLateLatching)(SrWeaver weaver, SrBool32 enable);

    /** @brief @ref srWeaverIsLateLatchingEnabled trampoline target. */
    SrResult (SR_CALL *pfnWeaverIsLateLatchingEnabled)(SrWeaver weaver, SrBool32* pEnabled);

    /** @brief @ref srWeaverSetShaderSRGBConversion trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetShaderSRGBConversion)(SrWeaver weaver, SrBool32 read, SrBool32 write);

    /** @brief @ref srWeaverGetPredictedEyePositions trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetPredictedEyePositions)(SrWeaver weaver, SrPoint3f* pLeft, SrPoint3f* pRight);

    /** @brief @ref srWeaverSetContrast trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetContrast)(SrWeaver weaver, float contrast);

    /** @brief @ref srWeaverGetContrast trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetContrast)(SrWeaver weaver, float* pContrast);

    /** @brief @ref srWeaverSetACTMode trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetACTMode)(SrWeaver weaver, int32_t mode);

    /** @brief @ref srWeaverGetACTMode trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetACTMode)(SrWeaver weaver, int32_t* pMode);

    /* ---- Weaver: DX11 (Windows only) -------------------------------- */
#ifdef _WIN32
    /** @brief @ref srCreateWeaverDX11 trampoline target. */
    SrResult (SR_CALL *pfnCreateWeaverDX11)(SrInstance instance, const SrWeaverCreateInfoDX11* pCreateInfo, SrWeaver* pWeaver);
    /** @brief @ref srWeaverSetInputTextureDX11 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetInputTextureDX11)(SrWeaver weaver, ID3D11ShaderResourceView* texture, int32_t width, int32_t height, int32_t dxgiFormat);
    /** @brief @ref srWeaverSetContextDX11 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetContextDX11)(SrWeaver weaver, ID3D11DeviceContext* context);

    /* ---- Weaver: DX12 (Windows only) -------------------------------- */

    /** @brief @ref srCreateWeaverDX12 trampoline target. */
    SrResult (SR_CALL *pfnCreateWeaverDX12)(SrInstance instance, const SrWeaverCreateInfoDX12* pCreateInfo, SrWeaver* pWeaver);
    /** @brief @ref srWeaverSetInputTextureDX12 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetInputTextureDX12)(SrWeaver weaver, ID3D12Resource* texture, int32_t width, int32_t height, int32_t dxgiFormat);
    /** @brief @ref srWeaverSetOutputFormatDX12 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetOutputFormatDX12)(SrWeaver weaver, int32_t dxgiFormat);
    /** @brief @ref srWeaverSetCommandListDX12 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetCommandListDX12)(SrWeaver weaver, ID3D12GraphicsCommandList* commandList);
    /** @brief @ref srWeaverSetViewportDX12 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetViewportDX12)(SrWeaver weaver, float x, float y, float w, float h, float minDepth, float maxDepth);
    /** @brief @ref srWeaverSetScissorRectDX12 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetScissorRectDX12)(SrWeaver weaver, int32_t left, int32_t top, int32_t right, int32_t bottom);
#endif /* _WIN32 */

    /* ---- Weaver: OpenGL --------------------------------------------- */

    /** @brief @ref srCreateWeaverGL trampoline target. */
    SrResult (SR_CALL *pfnCreateWeaverGL)(SrInstance instance, const SrWeaverCreateInfoGL* pCreateInfo, SrWeaver* pWeaver);
    /** @brief @ref srWeaverSetInputTextureGL trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetInputTextureGL)(SrWeaver weaver, SrGLuint texture, int32_t width, int32_t height, SrGLenum format);

    /* ---- Lens ----------------------------------------------------- */

    /** @brief @ref srCreateLens trampoline target. */
    SrResult (SR_CALL *pfnCreateLens)(SrInstance instance, const SrLensCreateInfo* pCreateInfo, SrLens* pLens);

    /** @brief @ref srDestroyLens trampoline target. */
    SrResult (SR_CALL *pfnDestroyLens)(SrLens lens);

    /** @brief @ref srLensEnable trampoline target. */
    SrResult (SR_CALL *pfnLensEnable)(SrLens lens);

    /** @brief @ref srLensDisable trampoline target. */
    SrResult (SR_CALL *pfnLensDisable)(SrLens lens);

    /** @brief @ref srLensIsEnabled trampoline target. */
    SrResult (SR_CALL *pfnLensIsEnabled)(SrLens lens, SrBool32* pEnabled);

    /** @brief @ref srLensIsEnabledByPreference trampoline target. */
    SrResult (SR_CALL *pfnLensIsEnabledByPreference)(SrLens lens, SrBool32* pEnabled);

    /** @brief @ref srLensGetSerialNumber trampoline target. */
    SrResult (SR_CALL *pfnLensGetSerialNumber)(SrLens lens, char* pBuffer, uint32_t bufferSize, uint32_t* pWritten);

    /** @brief @ref srLensGetVersion trampoline target. */
    SrResult (SR_CALL *pfnLensGetVersion)(SrLens lens, char* pBuffer, uint32_t bufferSize, uint32_t* pWritten);

    /* ---- System Sense --------------------------------------------- */

    /** @brief @ref srCreateSystemMonitor trampoline target. */
    SrResult (SR_CALL *pfnCreateSystemMonitor)(SrInstance instance, const SrSystemMonitorCreateInfo* pCreateInfo, SrSystemMonitor* pSense);

    /** @brief @ref srDestroySystemMonitor trampoline target. */
    SrResult (SR_CALL *pfnDestroySystemMonitor)(SrSystemMonitor sense);

    /** @brief @ref srSystemMonitorAddCallback trampoline target. */
    SrResult (SR_CALL *pfnSystemMonitorAddCallback)(SrSystemMonitor sense, PFN_srSystemEventCallback callback, void* userData);

    /** @brief @ref srSystemMonitorRemoveCallback trampoline target. */
    SrResult (SR_CALL *pfnSystemMonitorRemoveCallback)(SrSystemMonitor sense, PFN_srSystemEventCallback callback, void* userData);

    /* ---- Logging -------------------------------------------------- */

    /** @brief @ref srSetLogCallback trampoline target. */
    SrResult (SR_CALL *pfnSetLogCallback)(SrInstance instance, PFN_srLogCallback callback, void* userData);

    /** @brief @ref srLog trampoline target. */
    SrResult (SR_CALL *pfnLog)(SrInstance instance, int32_t level, const char* message);

    /* ---- New slots (append here) ------------------------------------- */

    /** @brief @ref srDisplayGetIdentifier trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetIdentifier)(SrDisplay display, uint64_t* pId);

    /** @brief @ref srGetRuntimeCapabilities trampoline target. */
    SrResult (SR_CALL *pfnGetRuntimeCapabilities)(SrInstance instance, SrRuntimeCapabilities* pCapabilities);

    /* ---- Weaver: Vulkan (Windows + Linux; appended for ABI forward-compat) --- */

    /** @brief @ref srCreateWeaverVulkan trampoline target. */
    SrResult (SR_CALL *pfnCreateWeaverVulkan)(SrInstance instance, const SrWeaverCreateInfoVulkan* pCreateInfo, SrWeaver* pWeaver);
    /** @brief @ref srWeaverSetInputTextureVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetInputTextureVulkan)(SrWeaver weaver, SrVkImageView imageView, int32_t width, int32_t height, SrVkFormat format);
    /** @brief @ref srWeaverSetOutputFrameBufferVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetOutputFrameBufferVulkan)(SrWeaver weaver, SrVkFramebuffer framebuffer, int32_t width, int32_t height, SrVkFormat format);
    /** @brief @ref srWeaverSetCommandBufferVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetCommandBufferVulkan)(SrWeaver weaver, SrVkCommandBuffer commandBuffer);
    /** @brief @ref srWeaverSetViewportVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetViewportVulkan)(SrWeaver weaver, int32_t left, int32_t top, int32_t right, int32_t bottom);
    /** @brief @ref srWeaverSetScissorRectVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetScissorRectVulkan)(SrWeaver weaver, int32_t left, int32_t top, int32_t right, int32_t bottom);
    /** @brief @ref srWeaverSetPresentOrigin trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetPresentOrigin)(SrWeaver weaver, int32_t panelXPx, int32_t panelYPx);
    /** @brief @ref srWeaverSnapToPhase trampoline target. */
    SrResult (SR_CALL *pfnWeaverSnapToPhase)(SrWeaver weaver, int32_t originX, int32_t originY,
                                             int32_t targetX, int32_t targetY,
                                             int32_t* pX, int32_t* pY);
    /* The anti-crosstalk coefficients belong with the weaver settings above,
     * but they are appended here on purpose: the runtime copies
     * min(tableSizeBytes, sizeof(table)) bytes, which tolerates a table that
     * grows at the end and nothing else. Inserting beside pfnWeaverGetACTMode
     * would shift every later slot and silently mis-dispatch for any
     * application built against an older header. */

    /** @brief @ref srWeaverSetCrosstalkStaticFactor trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetCrosstalkStaticFactor)(SrWeaver weaver, float factor);

    /** @brief @ref srWeaverGetCrosstalkStaticFactor trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetCrosstalkStaticFactor)(SrWeaver weaver, float* pFactor);

    /** @brief @ref srWeaverSetCrosstalkDynamicFactor trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetCrosstalkDynamicFactor)(SrWeaver weaver, float factor);

    /** @brief @ref srWeaverGetCrosstalkDynamicFactor trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetCrosstalkDynamicFactor)(SrWeaver weaver, float* pFactor);

    /** @brief @ref srWeaverWeaveSubmittedVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverWeaveSubmittedVulkan)(SrWeaver weaver, SrVkQueue queue);

    /** @brief @ref srInstanceGetConnectionState trampoline target. */
    SrResult (SR_CALL *pfnInstanceGetConnectionState)(SrInstance instance, SrConnectionState* pState);

    /** @brief @ref srGetPlatformInstanceId trampoline target. */
    SrResult (SR_CALL *pfnGetPlatformInstanceId)(SrInstance instance, uint64_t* pInstanceId);

    /* Appended, not filed beside the other weaver settings, for the reason
     * spelled out above pfnWeaverSetCrosstalkStaticFactor: the table may only
     * grow at the end. */

    /** @brief @ref srWeaverSetPhaseCenterAdjust trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetPhaseCenterAdjust)(SrWeaver weaver, float adjust);

    /** @brief @ref srWeaverGetPhaseCenterAdjust trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetPhaseCenterAdjust)(SrWeaver weaver, float* pAdjust);

    /** @brief @ref srWeaverSetPattern trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetPattern)(SrWeaver weaver, float pattern);

    /** @brief @ref srWeaverGetPattern trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetPattern)(SrWeaver weaver, float* pPattern);

    /* Appended after the display block for the same reason: the table may
     * only grow at the end. */

    /** @brief @ref srDisplayGetViewConeAngle trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetViewConeAngle)(SrDisplay display, float* pAngleDeg);

    /** @brief @ref srDisplayGetOptimalViewingDistance trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetOptimalViewingDistance)(SrDisplay display, float ipdMm, float* pDistanceMm);

    /* Appended for the same reason again: the table may only grow at the end.
     * These two belong together -- a target time is meaningless without the clock
     * it is expressed in -- but they are filed here rather than beside the weaver
     * and instance blocks they logically join. */

    /** @brief @ref srWeaverSetTargetTime trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetTargetTime)(SrWeaver weaver, uint64_t targetTimeUs);

    /** @brief @ref srGetTimeUs trampoline target. */
    SrResult (SR_CALL *pfnGetTimeUs)(SrInstance instance, uint64_t* pNowUs);

    /* Appended (ST-5788): 2D layer compose. The order is API-neutral; the
     * inputs are Direct3D 11 typed. Unlike the DX11 block above, the DX11
     * slot is NOT left out of non-Windows builds: it is declared there as an
     * untyped placeholder of the same size, so that every slot appended after
     * it keeps one index on every platform. */

    /** @brief @ref srWeaverSetComposeOrder trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeOrder)(SrWeaver weaver, SrWeaverComposeOrder order);

#ifdef _WIN32
    /** @brief @ref srWeaverSetComposeInputsDX11 trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeInputsDX11)(SrWeaver weaver, ID3D11ShaderResourceView* layer2D, ID3D11ShaderResourceView* zoneCoverage);
#else
    /** @brief Placeholder for the Windows-only DX11 slot; always NULL here. */
    void (*pfnReservedWeaverSetComposeInputsDX11)(void);
#endif

    /* Appended (ST-5795) after the compose slots, which keep one index on
     * every platform, so this one does too. */

    /** @brief @ref srDisplayGetEffectiveViews trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetEffectiveViews)(SrDisplay display, SrEffectiveViews* pViews);

    /* Appended (ST-5797): API-neutral, one index on every platform. */

    /** @brief @ref srWeaverSetComposeLayerUnchanged trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeLayerUnchanged)(SrWeaver weaver, SrBool32 unchanged);

    /* Appended (ST-5799): API-neutral, one index on every platform. */

    /** @brief @ref srWeaverSetComposeFilterStrength trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeFilterStrength)(SrWeaver weaver, float strength);

    /* ---- The macOS bring-up line's seven Metal weaver slots (ST-5801),
     * 86-92 after pfnDisplayGetOptimalViewingDistance on non-Windows (95-101
     * on Windows).  Reserved untyped on the Linux and q3 lines (always NULL
     * there, pfnReservedCreateWeaverMetal .. pfnReservedWeaverSetScissorRectMetal);
     * typed and implemented since the macOS line was rebased onto the Linux
     * line.  Pointer-sized either way, so the offsets did not move.  The
     * runtime fills them only when built with SR_HAVE_METAL_WEAVER (macOS);
     * elsewhere they stay NULL and the trampolines answer
     * SR_ERROR_FUNCTION_UNSUPPORTED.
     *
     * SLOT OWNERSHIP after pfnGetTimeUs (non-Windows index; add 9 on
     * Windows, where the nine DX11/DX12 slots are present):
     *   81-82  this line (ST-5788): pfnWeaverSetComposeOrder,
     *          pfnWeaverSetComposeInputsDX11 (untyped placeholder off Windows)
     *   83     this line (ST-5795): pfnDisplayGetEffectiveViews
     *   84     this line (ST-5797): pfnWeaverSetComposeLayerUnchanged
     *   85     this line (ST-5799): pfnWeaverSetComposeFilterStrength
     *   86-92  macos-bringup: pfnCreateWeaverMetal .. pfnWeaverSetScissorRectMetal
     *   93     Linux line (ST-5801): pfnWeaverSetComposeInputsGL (2D compose, OpenGL)
     *   94     Linux line (ST-5801 / ST-5792): pfnWeaverSetComposeInputsVulkan
     *          (2D compose, Vulkan)
     *   95     this line (ST-5804): pfnWeaverSetSimulatedViewer
     *   96     this line (ST-5805): pfnWeaverSetComposeLayerDirtyRects
     *   97     Linux line (ST-5481 phase B): pfnEnumerateDisplays
     *   98     Linux line (ST-5481 phase B): pfnDisplayGetRefreshRate
     *   99     rc-q3 line (ST-5481): pfnEnumerateMonitors (108 on Windows)
     *   100    q4 (ST-5875): pfnWeaverSetColorEncoding (109 on Windows)
     *   101-109 reserved for a future multi-viewer extension, not available
     *          in this release (110-118 on Windows):
     *          pfnReservedCreateViewerTracker ..
     *          pfnReservedSetMultiViewerConfig; untyped, always NULL
     *   110    reserved for a future display tracking-volume query:
     *          pfnReservedDisplayGetTrackingVolume (119 on Windows); untyped,
     *          always NULL
     *   111-112 this line (tracker rest gate, PR 2): pfnWeaverSetTrackingPolicy,
     *          pfnWeaverGetTrackingState (120-121 on Windows)
     *   113-114 this line (ST-5961): pfnWeaverSetTrackingLossMode,
     *          pfnWeaverGetTrackingLossMode (122-123 on Windows)
     *   115    q4 (srUnwrapEntitlementKey): pfnUnwrapEntitlementKey (124 on
     *          Windows)
     *   116    reserved for the same future multi-viewer extension
     *          (pfnReservedWeaverSetSimulatedViewers, 125 on Windows);
     *          untyped, always NULL
     *   117    q4 (2026-11-28): pfnDisplayGetRecommendedViewScale (126 on Windows)
     *   118+   free: the NEXT append on any line goes here (127 on Windows),
     *          and every other line must reserve it (by name, same size)
     *          before its own next append.  A dispatch table carries no
     *          per-slot identity, so a mismatched slot silently runs the
     *          wrong function.  tests/linux/test_dispatch_layout.cpp and
     *          tests/loader_fallback_test.cpp pin every index.
     * Type tags: SR_TYPE 19 is this line's SR_TYPE_EFFECTIVE_VIEWS, 20 is
     * macos-bringup's SR_TYPE_WEAVER_CREATE_INFO_METAL, 21 is this line's
     * SR_TYPE_SIMULATED_VIEWER, 22 / 24 / 25 are the Linux line's
     * SR_TYPE_WEAVER_ROUTING_INFO / _CAPABILITIES / SR_TYPE_DISPLAY_DESCRIPTOR
     * (ST-5481), 23 / 26 its SR_TYPE_DISPLAY_BINDING_INFO / _CAPABILITIES
     * (ST-5481 phase C, no dispatch slot), 27 SR_TYPE_LENS_BINDING_CAPABILITIES
     * (ST-5481 phase D3, no dispatch slot), 28
     * SR_TYPE_EYE_TRACKER_BINDING_CAPABILITIES (phase D4), 29 and 30 the Linux
     * window-motion structures SR_TYPE_WEAVER_WAYLAND_SURFACE_INFO and
     * SR_TYPE_WEAVER_MOTION_CAPABILITIES (no dispatch slot), 31
     * SR_TYPE_MONITOR_DESCRIPTOR (srEnumerateMonitors, slot 99), 32
     * SR_TYPE_DISPLAY_USER_PRESENCE_CAPABILITIES, 33-36 reserved for a future
     * multi-viewer extension (not available in this release); sr_types.h
     * holds the full allocation and the next free tag.
     *
     * The Linux line once declared pfnWeaverWeaveSubmittedVulkan,
     * pfnInstanceGetConnectionState, pfnGetPlatformInstanceId,
     * pfnWeaverSetTargetTime and pfnGetTimeUs as reserved (NULL) slots.
     * Since the merge pfnInstanceGetConnectionState is filled on every
     * platform; the other four are filled by the Windows runtime only and
     * stay NULL elsewhere (SR_ERROR_FUNCTION_UNSUPPORTED).  Their indices
     * never moved. */
    /** @brief @ref srCreateWeaverMetal trampoline target. */
    SrResult (SR_CALL *pfnCreateWeaverMetal)(SrInstance instance, const SrWeaverCreateInfoMetal* pCreateInfo, SrWeaver* pWeaver);
    /** @brief @ref srWeaverSetInputTextureMetal trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetInputTextureMetal)(SrWeaver weaver, SrMetalTexture texture, uint32_t width, uint32_t height, SrMetalPixelFormat format);
    /** @brief @ref srWeaverSetInputTexturesMetal trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetInputTexturesMetal)(SrWeaver weaver, SrMetalTexture left, SrMetalTexture right, uint32_t width, uint32_t height, SrMetalPixelFormat format);
    /** @brief @ref srWeaverSetOutputTextureMetal trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetOutputTextureMetal)(SrWeaver weaver, SrMetalTexture texture, uint32_t width, uint32_t height, SrMetalPixelFormat format);
    /** @brief @ref srWeaverSetCommandBufferMetal trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetCommandBufferMetal)(SrWeaver weaver, SrMetalCommandBuffer commandBuffer);
    /** @brief @ref srWeaverSetViewportMetal trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetViewportMetal)(SrWeaver weaver, int32_t left, int32_t top, int32_t right, int32_t bottom);
    /** @brief @ref srWeaverSetScissorRectMetal trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetScissorRectMetal)(SrWeaver weaver, int32_t left, int32_t top, int32_t right, int32_t bottom);

    /* ---- 2D compose inputs of the OpenGL and Vulkan weavers (ST-5801),
     * 93-94 non-Windows, 102-103 on Windows. Once reserved as untyped
     * placeholders (pfnReservedWeaverSetComposeInputsGL /
     * pfnReservedWeaverSetComposeInputsVulkan, #391); typed since the merge
     * with the Linux line, which implemented them. Pointer-sized either way,
     * so the offsets did not move. Present on
     * every platform: the GL and Vulkan weavers build on Windows too. */

    /** @brief @ref srWeaverSetComposeInputsGL trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeInputsGL)(SrWeaver weaver, SrGLuint layer2D, int32_t width, int32_t height, SrGLuint zoneCoverage);

    /** @brief @ref srWeaverSetComposeInputsVulkan trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeInputsVulkan)(SrWeaver weaver, SrVkImageView layer2D, SrVkFormat viewFormat, SrVkImageView zoneCoverage);

    /* Appended (ST-5804) after the reserved blocks: API-neutral, one index on
     * every platform (95 non-Windows, 104 on Windows, as listed above). */

    /** @brief @ref srWeaverSetSimulatedViewer trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetSimulatedViewer)(SrWeaver weaver, const SrSimulatedViewer* pViewer);

    /* Appended (ST-5805): API-neutral, one index on every platform (96
     * non-Windows, 105 on Windows, as listed above). */

    /** @brief @ref srWeaverSetComposeLayerDirtyRects trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetComposeLayerDirtyRects)(SrWeaver weaver, const SrRecti* pRects, uint32_t count);

    /* Appended on the Linux line (ST-5481 phase B, display enumeration for an
     * external display controller): API-neutral, 97-98 non-Windows, 106-107 on
     * Windows. q3 must carry both by name before its own next append. */

    /** @brief @ref srEnumerateDisplays trampoline target. */
    SrResult (SR_CALL *pfnEnumerateDisplays)(SrInstance instance, uint32_t* pCount, SrDisplayDescriptor* pDescriptors);

    /** @brief @ref srDisplayGetRefreshRate trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetRefreshRate)(SrDisplay display, float* pHz);

    /* Appended (ST-5481, every monitor for a display controller): API-neutral,
     * 99 non-Windows, 108 on Windows. The Linux line must carry it by name
     * before its own next append. */

    /** @brief @ref srEnumerateMonitors trampoline target. */
    SrResult (SR_CALL *pfnEnumerateMonitors)(SrInstance instance, uint32_t* pCount, SrMonitorDescriptor* pMonitors);

    /* Appended (ST-5875, HDR10 weaving): API-neutral, 100 non-Windows, 109 on
     * Windows. Every other line must carry it by name before its own next
     * append. */

    /** @brief @ref srWeaverSetColorEncoding trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetColorEncoding)(SrWeaver weaver, SrColorEncoding input, SrColorEncoding output);

    /* Reserved for a future multi-viewer extension, which is not available
     * in this release: 101-109 non-Windows, 110-118 on Windows, in this
     * order. Untyped placeholders with no API behind them; the runtime never
     * fills them (always NULL), so a caller that expects them gets
     * SR_ERROR_FUNCTION_UNSUPPORTED instead of whatever a later append put
     * at the same index. Pointer-sized, so the offsets of the slots after
     * them do not move when they are given types. */
    void (*pfnReservedCreateViewerTracker)(void);
    void (*pfnReservedDestroyViewerTracker)(void);
    void (*pfnReservedViewerTrackerGetViewers)(void);
    void (*pfnReservedViewerTrackerAddCallback)(void);
    void (*pfnReservedViewerTrackerRemoveCallback)(void);
    void (*pfnReservedWeaverGetViewers)(void);
    void (*pfnReservedWeaverSetMultiViewerMode)(void);
    void (*pfnReservedGetMultiViewerConfig)(void);
    void (*pfnReservedSetMultiViewerConfig)(void);

    /* Reserved for a future display tracking-volume query, 110 non-Windows /
     * 119 on Windows; not available in this release. Untyped, never filled
     * (always NULL). */
    void (*pfnReservedDisplayGetTrackingVolume)(void);

    /* Appended (tracker rest gate, PR 2): API-neutral, 111-112 non-Windows,
     * 120-121 on Windows. Every other line (Linux, LeiaSR-rnd, the multi-viewer
     * and tracking-volume branches) must carry them by name before its own next
     * append. */

    /** @brief @ref srWeaverSetTrackingPolicy trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetTrackingPolicy)(SrWeaver weaver, SrTrackingPolicy policy);

    /** @brief @ref srWeaverGetTrackingState trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetTrackingState)(SrWeaver weaver, SrTrackingState* pState);

    /* Appended (ST-5961): API-neutral, 113-114 non-Windows, 122-123 on Windows.
     * Every other line must carry them by name before its own next append. */

    /** @brief @ref srWeaverSetTrackingLossMode trampoline target. */
    SrResult (SR_CALL *pfnWeaverSetTrackingLossMode)(SrWeaver weaver, SrTrackingLossMode mode);

    /** @brief @ref srWeaverGetTrackingLossMode trampoline target. */
    SrResult (SR_CALL *pfnWeaverGetTrackingLossMode)(SrWeaver weaver, SrTrackingLossMode* pMode);

    /* Appended (srUnwrapEntitlementKey, sr_entitlement.h): API-neutral, 115 non-Windows, 124 on
     * Windows. Every other line must carry it by name before its own next append. */

    /** @brief @ref srUnwrapEntitlementKey trampoline target. */
    SrResult (SR_CALL *pfnUnwrapEntitlementKey)(SrInstance instance, const SrEntitlementUnwrapInfo* pInfo,
                                                uint8_t* pSealed, uint32_t sealedCapacity, uint32_t* pSealedSize);

    /* Reserved for a future multi-viewer extension, 116 non-Windows, 125 on Windows; not
     * available in this release. Untyped and always NULL, so the slot means the same function in
     * every runtime. */
    void (*pfnReservedWeaverSetSimulatedViewers)(void);

    /* Appended (q4, 2026-11-28): the recommended per-view scale, 117 non-Windows, 126 on Windows.
     * Every other line must carry it by name before its own next append. */

    /** @brief @ref srDisplayGetRecommendedViewScale trampoline target. */
    SrResult (SR_CALL *pfnDisplayGetRecommendedViewScale)(SrDisplay display, float* pScaleX, float* pScaleY);

} SrDispatchTable;

/* ------------------------------------------------------------------ */
/* Loader error reporting                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Return a human-readable description of the last loader error.
 *
 * When the runtime shared library cannot be located or loaded, this
 * function returns a static string describing what went wrong. The
 * returned pointer remains valid for the lifetime of the process and
 * must not be freed by the caller.
 *
 * If no error has occurred the function returns an empty string.
 *
 * @return A null-terminated C string describing the last loader error.
 */
const char* SR_CALL srGetLastLoaderError(void);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_loader */

#endif /* SR_LOADER_H */
