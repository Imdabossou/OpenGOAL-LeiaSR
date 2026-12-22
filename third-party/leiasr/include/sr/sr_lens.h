/**
 * @file sr_lens.h
 * @brief Switchable lens control.
 *
 * The display contains a switchable backlight lens that can be
 * toggled between 2D (lens off) and lightfield/3D (lens on) modes.
 * This header provides functions to create a lens controller, enable
 * or disable the lens, and query lens hardware information.
 *
 * A lens handle may be created in normal mode or admin mode.
 * Admin mode grants access to privileged operations such as forcing
 * the lens off regardless of other applications. Functions that
 * require admin privileges return @ref SR_ERROR_FEATURE_NOT_SUPPORTED
 * when called on a handle created without the @c admin flag.
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_lens Lens
 * @ingroup sr_c_api
 * @brief Switchable lens control.
 * @{
 */

#ifndef SR_LENS_H
#define SR_LENS_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Creation info                                                       */
/* ------------------------------------------------------------------ */

/**
 * @struct SrLensCreateInfo
 * @brief Parameters for creating a lens controller handle.
 *
 * Pass this structure to @ref srCreateLens. In C++ the @c sType field
 * defaults to @ref SR_TYPE_LENS_CREATE_INFO via in-class member
 * initialization; in C use the like-named function-style macro to obtain
 * a compound literal with @c sType already set, for example, 
 * @code SrLensCreateInfo ci = SrLensCreateInfo(.admin = SR_TRUE); @endcode
 */
typedef struct SrLensCreateInfo {
#ifdef __cplusplus
    /** Structure type tag.  @ref SR_TYPE_LENS_CREATE_INFO. */
    SrStructureType sType = SR_TYPE_LENS_CREATE_INFO;
    /** Pointer to an extension structure, or @c NULL. */
    const void*     pNext = nullptr;
    /**
     * If @ref SR_TRUE, the lens handle is created with administrative
     * privileges, enabling operations such as forced lens disable that
     * override user preferences. If @ref SR_FALSE, only standard
     * enable/disable operations are available.
     */
    SrBool32        admin = SR_FALSE;
#else
    SrStructureType sType;
    const void*     pNext;
    SrBool32        admin;
#endif
} SrLensCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrLensCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrLensCreateInfo with @c sType pre-filled and the
 *        remaining fields zero-defaulted. C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrLensCreateInfo(...)                  \
    (SrLensCreateInfo){                        \
        .sType = SR_TYPE_LENS_CREATE_INFO,     \
        .pNext = NULL,                         \
        .admin = SR_FALSE,                     \
        __VA_ARGS__                            \
    }
#endif

/**
 * @section sr_lens_binding One lens per SR display
 *
 * A lens created without an @ref SrDisplayBindingInfo (or with display id 0)
 * switches the lens of the SR display the service considers active, as it
 * always has; when the active display changes, it follows.
 *
 * Chaining an @ref SrDisplayBindingInfo that names an
 * @ref SR_DISPLAY_CONFIDENCE_FPC_VERIFIED display binds the lens to that
 * display's own lens for the handle's whole life, the active display's
 * included: it does not follow a later change of active display.
 * @ref srLensEnable, @ref srLensDisable, @ref srLensIsEnabled and
 * @ref srLensIsEnabledByPreference act on that panel only, and the request
 * counts together with those of every other application bound to it. The
 * service holds each lens it drives in 2D until an application asks for 3D.
 * Forcing the lens to 2D (admin) still applies to every panel. The panel does
 * not need a calibration for its lens to be bound.
 *
 * Within one instance, every lens handle bound to the same display, and every
 * weaver bound to it without external routing, share one request: the last
 * @ref srLensEnable or @ref srLensDisable from any of them is the instance's
 * request for that panel. @ref srDestroyLens does not withdraw it; call
 * @ref srLensDisable first, or the request stands until the instance is
 * destroyed. Unbound handles share the active display's request the same way.
 *
 * Binding another display fails with @ref SR_ERROR_DEVICE_NOT_AVAILABLE when
 * it is known from its EDID only, when its FPC is not connected, and when the
 * service predates per-device lenses or drives one lens (Linux); the log says
 * which. A connected FPC that is not yet authenticated binds, but its lens
 * stays 2D until the service has authenticated it. Binding the active display does not fail for the last two reasons:
 * the handle then follows the active display, as an unbound one does, and
 * the log says so once. An id the enumeration does not report fails with
 * @ref SR_ERROR_DISPLAY_NOT_FOUND.
 *
 * Query @ref SrLensBindingCapabilities through @ref srGetRuntimeCapabilities
 * to tell a runtime that binds lenses from one that refuses every binding but
 * the active display's. It reports the runtime: whether the service on this
 * machine is new enough is only known when @ref srCreateLens answers.
 */

/**
 * @struct SrLensBindingCapabilities
 * @brief Whether this runtime binds a lens to an SR display other than the
 *        active one.
 *
 * Chain it on the @c pNext of @ref SrRuntimeCapabilities before calling
 * @ref srGetRuntimeCapabilities; a runtime that predates it leaves
 * @c lensPerDevice as initialised (@ref SR_FALSE).
 */
typedef struct SrLensBindingCapabilities {
#ifdef __cplusplus
    SrStructureType sType         = SR_TYPE_LENS_BINDING_CAPABILITIES; /**< @ref SR_TYPE_LENS_BINDING_CAPABILITIES. */
    void*           pNext         = nullptr;  /**< Pointer to an extension structure, or @c NULL. */
    SrBool32        lensPerDevice = SR_FALSE; /**< @ref SR_TRUE if @ref SrDisplayBindingInfo on @ref SrLensCreateInfo can name a non-active display. */
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        lensPerDevice;
#endif
} SrLensBindingCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrLensBindingCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrLensBindingCapabilities with @c sType pre-filled.  C-only.
 */
#define SrLensBindingCapabilities(...)                        \
    (SrLensBindingCapabilities){                              \
        .sType         = SR_TYPE_LENS_BINDING_CAPABILITIES,   \
        .pNext         = NULL,                                \
        .lensPerDevice = SR_FALSE,                            \
        __VA_ARGS__                                           \
    }
#endif

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a lens controller handle.
 *
 * @param instance    A valid SR instance handle.
 * @param pCreateInfo Pointer to an @ref SrLensCreateInfo structure
 *                    describing the desired configuration.
 * @param pLens       Pointer that receives the newly created
 *                    @ref SrLens handle on success.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or
 *         @p pLens is @c NULL, or if @p pCreateInfo->sType is
 *         incorrect.
 * @return @ref SR_ERROR_LENS_NOT_AVAILABLE if no lens hardware is
 *         detected, or if @p instance has no connection to the SR
 *         service: with @ref SR_NETWORK_MODE_STANDALONE, the service
 *         did not answer when the instance was created. Such an
 *         instance never gains a lens; destroy it and create a new
 *         one once the service runs. With no lens handle, nothing
 *         that takes an @ref SrLens is available, including
 *         @ref srLensGetSerialNumber.
 * @return @ref SR_ERROR_DEVICE_NOT_AVAILABLE if an @ref SrDisplayBindingInfo
 *         names a display whose lens the service does not drive
 *         (see @ref sr_lens_binding).
 * @return @ref SR_ERROR_DISPLAY_NOT_FOUND if an @ref SrDisplayBindingInfo
 *         names an id @ref srEnumerateDisplays does not report.
 * @return @ref SR_ERROR_OUT_OF_MEMORY on allocation failure.
 */
SrResult SR_CALL srCreateLens(SrInstance instance,
                              const SrLensCreateInfo* pCreateInfo,
                              SrLens* pLens);

/**
 * @brief Destroy a lens controller and release its resources.
 *
 * After this call the handle is invalid and must not be used.
 * Passing @c NULL is safe and returns @ref SR_SUCCESS.
 *
 * @param lens  The lens handle to destroy, or @c NULL.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is not a valid
 *         handle.
 */
SrResult SR_CALL srDestroyLens(SrLens lens);

/* ------------------------------------------------------------------ */
/* Enable / disable                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Request that the lightfield lens be enabled (3D mode).
 *
 * If the lens is already enabled this is a no-op that returns
 * @ref SR_SUCCESS. Enabling the lens may take a brief moment to
 * complete physically; subsequent @ref srLensIsEnabled queries will
 * reflect the updated state once the hardware acknowledges the change.
 *
 * @param lens  A valid lens handle.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is invalid.
 * @return @ref SR_ERROR_LENS_NOT_AVAILABLE if the lens hardware has
 *         become unavailable, or the instance the lens was created from
 *         has been destroyed (create a new lens on a new instance).
 *
 * While the connection to the SR Service is down (for example, when the service is
 * restarting) the request is kept and returns @ref SR_SUCCESS; the
 * runtime hands it to the service as soon as it has reconnected.
 */
SrResult SR_CALL srLensEnable(SrLens lens);

/**
 * @brief Request that the lightfield lens be disabled (2D mode).
 *
 * If the lens is already disabled this is a no-op that returns
 * @ref SR_SUCCESS.
 *
 * @param lens  A valid lens handle.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is invalid.
 * @return @ref SR_ERROR_LENS_NOT_AVAILABLE if the lens hardware has
 *         become unavailable, or the instance the lens was created from
 *         has been destroyed (create a new lens on a new instance).
 *
 * Kept across a loss of the connection to the SR Service in the same
 * way as @ref srLensEnable.
 */
SrResult SR_CALL srLensDisable(SrLens lens);

/* ------------------------------------------------------------------ */
/* State queries                                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Query whether the lens is currently enabled.
 *
 * This is the physical state of the lens as the service last read it
 * from the hardware, whoever switched it. It is @ref SR_FALSE while the
 * service has no lens.
 *
 * @param lens     A valid lens handle.
 * @param enabled  Pointer to an @ref SrBool32 that receives
 *                 @ref SR_TRUE if the lens is on, @ref SR_FALSE
 *                 otherwise.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p enabled is @c NULL.
 * @return @ref SR_ERROR_PLATFORM_DISCONNECTED while the connection to
 *         the SR Service is down (for example, when the service is restarting).
 *         Nothing is written to @p enabled: the last known state is
 *         not the current one. The runtime reconnects on its own; call
 *         again later (@ref srInstanceGetConnectionState).
 *         Not on Windows: there the last known state is written and
 *         @ref SR_SUCCESS returned while the runtime reconnects, because
 *         shipped applications call the legacy query without a try/catch.
 */
SrResult SR_CALL srLensIsEnabled(SrLens lens, SrBool32* enabled);

/**
 * @brief Query whether the service wants the lens enabled.
 *
 * The service enables the lens when at least one connected application
 * has asked for it (@ref srLensEnable, an instance created with
 * `lensPreference` set, or the weaver's own vote while it weaves on the
 * SR panel) and the lens is not forced to 2D by an administrator. This
 * function reports that decision, independently of the current hardware
 * state (@ref srLensIsEnabled): it is already @ref SR_TRUE while the lens
 * is still switching on, and @ref SR_FALSE as soon as the last application
 * withdraws, before the lens has switched off; the two can also differ
 * while the lens is unavailable.
 *
 * @param lens     A valid lens handle.
 * @param enabled  Pointer to an @ref SrBool32 that receives
 *                 @ref SR_TRUE if the service wants the lens on,
 *                 @ref SR_FALSE otherwise.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is invalid.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p enabled is @c NULL.
 * @return @ref SR_ERROR_PLATFORM_DISCONNECTED while the connection to
 *         the SR Service is down (for example, when the service is restarting).
 *         Nothing is written to @p enabled: the last known state is
 *         not the current one. The runtime reconnects on its own; call
 *         again later (@ref srInstanceGetConnectionState).
 *         Not on Windows: there the last known state is written and
 *         @ref SR_SUCCESS returned while the runtime reconnects, because
 *         shipped applications call the legacy query without a try/catch.
 */
SrResult SR_CALL srLensIsEnabledByPreference(SrLens lens,
                                             SrBool32* enabled);

/* ------------------------------------------------------------------ */
/* Hardware information                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Retrieve the lens module's serial number as a UTF-8 string.
 *
 * If @p buffer is @c NULL the function writes the required buffer
 * size (including the null terminator) to @p written and returns
 * @ref SR_SUCCESS. Otherwise, the serial number is copied into
 * @p buffer, truncated to @p bufferSize bytes (always null-terminated
 * if @p bufferSize > 0), and the number of bytes written (excluding
 * the null terminator) is stored in @p written.
 *
 * @param lens        A valid lens handle.
 * @param buffer      Destination buffer, or @c NULL to query the
 *                    required size.
 * @param bufferSize  Size of @p buffer in bytes (ignored when
 *                    @p buffer is @c NULL).
 * @param written     Pointer that receives either the required buffer
 *                    size (when @p buffer is @c NULL) or the number of
 *                    bytes written excluding the null terminator.
 *                    May be @c NULL if the caller does not need this
 *                    information.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is invalid.
 * @return @ref SR_ERROR_LENS_NOT_AVAILABLE if the hardware serial
 *         number cannot be read.
 */
SrResult SR_CALL srLensGetSerialNumber(SrLens lens,
                                       char* buffer,
                                       uint32_t bufferSize,
                                       uint32_t* written);

/**
 * @brief Retrieve the lens module's firmware version as a UTF-8
 *        string.
 *
 * Buffer semantics are identical to @ref srLensGetSerialNumber:
 * pass @c NULL for @p buffer to query the required size.
 *
 * @param lens        A valid lens handle.
 * @param buffer      Destination buffer, or @c NULL to query the
 *                    required size.
 * @param bufferSize  Size of @p buffer in bytes (ignored when
 *                    @p buffer is @c NULL).
 * @param written     Pointer that receives either the required buffer
 *                    size (when @p buffer is @c NULL) or the number of
 *                    bytes written excluding the null terminator.
 *                    May be @c NULL if the caller does not need this
 *                    information.
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p lens is invalid.
 * @return @ref SR_ERROR_LENS_NOT_AVAILABLE if the firmware version
 *         cannot be read.
 */
SrResult SR_CALL srLensGetVersion(SrLens lens,
                                  char* buffer,
                                  uint32_t bufferSize,
                                  uint32_t* written);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_lens */

#endif /* SR_LENS_H */
