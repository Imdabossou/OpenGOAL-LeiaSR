/**
 * @file sr_instance.h
 * @brief SR instance lifecycle: creation, initialization, and destruction.
 *
 * An @ref SrInstance is the root object of the SR SDK. Every other object
 * is created from it, and it manages the connection to the SR runtime
 * service. Destroy those objects before the instance (see
 * @ref srDestroyInstance).
 *
 * Typical usage (C++; for C see the @ref SrInstanceCreateInfo macro):
 * @code
 *   SrInstance instance = nullptr;
 *   SrInstanceCreateInfo ci = {};  // sType + apiVersion defaulted
 *
 *   srCreateInstance(&ci, &instance);
 *
 *   srCreateEyeTracker(instance, ...);
 *   srEyeTrackerAddCallback(...);
 *
 *   srInitialize(instance);
 *
 *   while (running) { render_frame(); }
 *
 *   srDestroyInstance(instance);
 * @endcode
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_instance Instance
 * @ingroup sr_c_api
 * @brief SR instance lifecycle: creation, initialization, and destruction.
 * @{
 */

#ifndef SR_INSTANCE_H
#define SR_INSTANCE_H
#include <stdint.h>

#include "sr_types.h"
#include "sr_version.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Enumerations                                                        */
/* ------------------------------------------------------------------ */

/**
 * @enum SrNetworkMode
 * @brief Specifies how the instance connects to the SR runtime service.
 */
typedef enum SrNetworkMode {
    /** Connect to the SR service if it answers within three connect
     *  attempts; otherwise continue without a service connection,
     *  in which case @ref srCreateLens returns
     *  @ref SR_ERROR_LENS_NOT_AVAILABLE. */
    SR_NETWORK_MODE_STANDALONE          = 0,

    /** Connect as a blocking client to a remote SR service. */
    SR_NETWORK_MODE_CLIENT              = 1,

    /** Act as a server that other clients may connect to. */
    SR_NETWORK_MODE_SERVER              = 2,

    /** Connect as a non-blocking client; calls return immediately. */
    SR_NETWORK_MODE_NON_BLOCKING_CLIENT = 3,

    /** @internal Force 32-bit enum width. */
    SR_NETWORK_MODE_MAX_ENUM            = 0x7FFFFFFF
} SrNetworkMode;

/**
 * @enum SrConnectionState
 * @brief State of the instance's connection to the SR platform.
 *
 * Reported by @ref srInstanceGetConnectionState. This describes the
 * transport to the SR platform only; it says nothing about whether a
 * viewer is currently being tracked.
 */
typedef enum SrConnectionState {
    /** The platform is reachable, or runs in-process for this instance. */
    SR_CONNECTION_STATE_CONNECTED    = 1,

    /**
     * The connection to the platform is lost. The SDK reconnects in the
     * background and reports @ref SR_CONNECTION_STATE_CONNECTED again once
     * it has.
     */
    SR_CONNECTION_STATE_DISCONNECTED = 2,

    /**
     * Reserved. This runtime never returns it: a reconnect in progress
     * reports @ref SR_CONNECTION_STATE_DISCONNECTED. Do not write code
     * that waits for it.
     */
    SR_CONNECTION_STATE_RECONNECTING = 3,

    /** @internal Force 32-bit enum width. */
    SR_CONNECTION_STATE_MAX_ENUM     = 0x7FFFFFFF
} SrConnectionState;

/* ------------------------------------------------------------------ */
/* Structures                                                          */
/* ------------------------------------------------------------------ */

/**
 * @struct SrInstanceCreateInfo
 * @brief Parameters for creating an SR instance.
 *
 * Pass a pointer to this structure to @ref srCreateInstance. In C++ the
 * @c sType field defaults to @ref SR_TYPE_INSTANCE_CREATE_INFO via in-class
 * member initialization; in C use the like-named function-style macro to
 * obtain a compound literal with @c sType already set, for example, 
 * @code SrInstanceCreateInfo ci = SrInstanceCreateInfo(.applicationName = "my-app"); @endcode
 */
typedef struct SrInstanceCreateInfo {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_INSTANCE_CREATE_INFO. */
    SrStructureType  sType           = SR_TYPE_INSTANCE_CREATE_INFO;
    /** @brief Pointer to an extension structure, or @c NULL. */
    const void*      pNext           = nullptr;
    /**
     * @brief Requested API version.
     *
     * Defaults to @ref SR_CURRENT_API_VERSION -- the version that the
     * headers in this SDK release correspond to. Override only when
     * deliberately requesting a different version; the runtime returns
     * @ref SR_ERROR_API_VERSION_UNSUPPORTED if the requested version
     * cannot be satisfied.
     */
    uint64_t         apiVersion      = SR_CURRENT_API_VERSION;
    /** @brief Network communication mode.  See @ref SrNetworkMode. */
    SrNetworkMode    networkMode     = SR_NETWORK_MODE_STANDALONE;
    /**
     * @brief Lens startup preference.
     *
     * Set to @ref SR_TRUE to request that the lenticular lens be
     * activated as soon as the instance is initialised. Set to
     * @ref SR_FALSE to leave it off until the application explicitly
     * enables it.
     */
    SrBool32         lensPreference  = SR_FALSE;
    /**
     * @brief Optional application name for diagnostics and logging.
     *
     * May be @c NULL.  If provided the string is copied internally and
     * the caller may free it after @ref srCreateInstance returns.
     */
    const char*      applicationName = nullptr;
#else
    SrStructureType  sType;
    const void*      pNext;
    uint64_t         apiVersion;
    SrNetworkMode    networkMode;
    SrBool32         lensPreference;
    const char*      applicationName;
#endif
} SrInstanceCreateInfo;

#if !defined(__cplusplus)
/**
 * @def SrInstanceCreateInfo
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrInstanceCreateInfo with @c sType pre-filled and the
 *        remaining fields zero-defaulted. C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrInstanceCreateInfo(...)                       \
    (SrInstanceCreateInfo){                             \
        .sType           = SR_TYPE_INSTANCE_CREATE_INFO,\
        .pNext           = NULL,                        \
        .apiVersion      = SR_CURRENT_API_VERSION,      \
        .networkMode     = SR_NETWORK_MODE_STANDALONE,  \
        .lensPreference  = SR_FALSE,                    \
        .applicationName = NULL,                        \
        __VA_ARGS__                                     \
    }
#endif

/**
 * @enum SrWeaverBackendFlagBits
 * @brief Graphics weaver backends a runtime can support.
 *
 * Used as a bitmask in @ref SrRuntimeCapabilities::weaverBackends.
 */
typedef enum SrWeaverBackendFlagBits {
    /** Direct3D 11 weaver backend. */
    SR_WEAVER_BACKEND_DX11_BIT   = 0x00000001,
    /** Direct3D 12 weaver backend. */
    SR_WEAVER_BACKEND_DX12_BIT   = 0x00000002,
    /** OpenGL weaver backend. */
    SR_WEAVER_BACKEND_OPENGL_BIT = 0x00000004,
    /** Vulkan weaver backend. */
    SR_WEAVER_BACKEND_VULKAN_BIT = 0x00000008,
    /** Metal weaver backend. */
    SR_WEAVER_BACKEND_METAL_BIT  = 0x00000010,
    /** @internal Force 32-bit enum width. */
    SR_WEAVER_BACKEND_MAX_ENUM   = 0x7FFFFFFF
} SrWeaverBackendFlagBits;

/**
 * @struct SrRuntimeCapabilities
 * @brief Optional features advertised by the loaded runtime.
 *
 * Lets an application discover what the runtime supports up front,
 * instead of probing by calling a feature and inspecting the result
 * code. In C++ the @c sType field defaults to
 * @ref SR_TYPE_RUNTIME_CAPABILITIES via in-class member initialization;
 * in C use the like-named function-style macro to obtain a compound
 * literal with @c sType already set, for example, 
 * @code SrRuntimeCapabilities caps = SrRuntimeCapabilities(); @endcode
 * Then call @ref srGetRuntimeCapabilities; the runtime fills the
 * remaining fields. The set may grow over later API versions; new
 * fields are added by chaining an extension struct via @c pNext.
 */
typedef struct SrRuntimeCapabilities {
#ifdef __cplusplus
    /** @brief Structure type tag.  @ref SR_TYPE_RUNTIME_CAPABILITIES. */
    SrStructureType sType              = SR_TYPE_RUNTIME_CAPABILITIES;
    /** @brief Pointer to an extension structure, or @c NULL. */
    void*           pNext              = nullptr;
    /**
     * @brief @ref SR_TRUE if the runtime can create a gesture recognizer.
     *
     * @ref SR_FALSE on builds where gesture recognition is unavailable
     * (e.g. 32-bit Windows), where @ref srCreateGestureRecognizer would
     * return @ref SR_ERROR_FEATURE_NOT_SUPPORTED.
     */
    SrBool32        gestureRecognition = SR_FALSE;
    /**
     * @brief Bitmask of supported weaver backends.
     *
     * A combination of @ref SrWeaverBackendFlagBits values.  A backend
     * whose bit is clear is not available in this runtime build and its
     * @c srCreateWeaver* entry point will fail.
     */
    SrFlags64       weaverBackends     = 0;
#else
    SrStructureType sType;
    void*           pNext;
    SrBool32        gestureRecognition;
    SrFlags64       weaverBackends;
#endif
} SrRuntimeCapabilities;

#if !defined(__cplusplus)
/**
 * @def SrRuntimeCapabilities
 * @brief Function-style macro yielding a compound literal of type
 *        @ref SrRuntimeCapabilities with @c sType pre-filled and the
 *        remaining fields zero-defaulted. C-only; C++ uses the in-class
 *        member defaults instead.
 */
#define SrRuntimeCapabilities(...)                          \
    (SrRuntimeCapabilities){                                \
        .sType              = SR_TYPE_RUNTIME_CAPABILITIES, \
        .pNext              = NULL,                         \
        .gestureRecognition = SR_FALSE,                     \
        .weaverBackends     = 0,                            \
        __VA_ARGS__                                         \
    }
#endif

/* ------------------------------------------------------------------ */
/* Functions                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Create a new SR instance.
 *
 * Allocates and partially initializes an SR instance. After creation
 * the caller should register any desired senses (eye tracking, hand
 * tracking, etc.) and callbacks, then call @ref srInitialize to
 * finalise setup and begin communication with the SR runtime service.
 *
 * @param[in]  pCreateInfo  Pointer to a valid @ref SrInstanceCreateInfo
 *                          structure.  Must not be @c NULL.
 * @param[out] pInstance    On success, receives a handle to the newly
 *                          created instance. Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCreateInfo or
 *         @p pInstance is @c NULL, or if required fields are invalid.
 * @return @ref SR_ERROR_API_VERSION_UNSUPPORTED if the requested
 *         @c apiVersion is not supported by this runtime.
 * @return @ref SR_ERROR_OUT_OF_MEMORY if allocation fails.
 * @return @ref SR_ERROR_RUNTIME_UNAVAILABLE if the SR service cannot
 *         be contacted.
 * @return @ref SR_ERROR_PLATFORM_MISMATCH if the loaded SR platform
 *         libraries come from different builds.
 *
 * @note A failed runtime load is retried on the next call.
 *
 * @note The returned instance is not fully operational until
 *       @ref srInitialize is called.
 *
 * @see srInitialize
 * @see srDestroyInstance
 */
SrResult SR_CALL srCreateInstance(const SrInstanceCreateInfo* pCreateInfo,
                                  SrInstance*                  pInstance);

/**
 * @brief Destroy an SR instance and release all associated resources.
 *
 * Destroy every object created from this instance (weavers, displays,
 * eye trackers, hand trackers, gesture recognizers, lenses, system
 * monitors) with its own destroy function first. This function does not
 * free their handles, and using or destroying one after the instance is
 * gone is undefined behaviour. After this call the @p instance handle is
 * invalid and must not be used again.
 *
 * @param[in] instance  The instance to destroy. May be @c NULL, in
 *                      which case the call is a no-op.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 *
 * @note This function blocks until all internal threads have been
 *       joined and all pending callbacks have completed.
 *
 * @see srCreateInstance
 */
SrResult SR_CALL srDestroyInstance(SrInstance instance);

/**
 * @brief Finalise instance initialisation and start the runtime.
 *
 * This function must be called exactly once, after all senses
 * (such as eye tracker or hand tracker) and their callbacks have been
 * registered on the instance. It completes the connection to the
 * SR service, starts internal worker threads, and begins delivering
 * sensor data through registered callbacks.
 *
 * @param[in] instance  A valid instance handle returned by
 *                      @ref srCreateInstance.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_RUNTIME_FAILURE if the runtime fails to start.
 *
 * @note Calling this function more than once on the same instance
 *       returns @ref SR_ERROR_VALIDATION_FAILURE.
 *
 * @see srCreateInstance
 */
SrResult SR_CALL srInitialize(SrInstance instance);

/**
 * @brief Query the runtime version string.
 *
 * Writes the null-terminated product version of the SR runtime into the
 * caller-provided buffer, in the form
 * @c "<major>.<minor>.<patch>+<build>.<commit>" (e.g.
 * @c "1.37.0+1710.7d6346e21c") -- the version the installed-programs
 * list shows for the SR platform.  A developer build may report build
 * @c 0 or only @c "<major>.<minor>.<patch>".  Treat everything after
 * the @c '+' as opaque.  64 bytes is ample.  If the buffer is too small
 * the string is truncated and null-terminated at position
 * @p bufferSize - 1.
 *
 * @param[in]  instance    A valid, initialised instance handle.
 * @param[out] pBuffer     Destination buffer for the version string.
 *                         Must not be @c NULL.
 * @param[in]  bufferSize  Size of @p pBuffer in bytes, including space
 *                         for the null terminator.  Must be >= 1.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pBuffer is @c NULL or
 *         @p bufferSize is 0.
 *
 * @note The runtime version may differ from the compile-time API
 *       version returned by @ref srGetApiVersion.
 *
 * @see srGetApiVersion
 */
SrResult SR_CALL srGetRuntimeVersion(SrInstance instance,
                                     char*      pBuffer,
                                     uint32_t   bufferSize);

/**
 * @brief Return the compile-time API version.
 *
 * Writes the API version that the application was compiled against
 * (that is, @ref SR_CURRENT_API_VERSION) into @p pVersion. This value is
 * determined entirely at compile time and does not require a running
 * instance.
 *
 * @param[out] pVersion  Receives the packed API version. Must not be
 *                       @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pVersion is @c NULL.
 *
 * @note This is a header-only convenience. The value is identical to
 *       @ref SR_CURRENT_API_VERSION and can be used without creating
 *       an instance.
 *
 * @see srGetRuntimeVersion
 * @see SR_CURRENT_API_VERSION
 */
SrResult SR_CALL srGetApiVersion(uint64_t* pVersion);

/**
 * @brief Query the optional features supported by the loaded runtime.
 *
 * Fills @p pCapabilities with the feature set of the runtime backing
 * @p instance, so the application can branch on availability instead of
 * probing by calling a feature and checking for
 * @ref SR_ERROR_FEATURE_NOT_SUPPORTED.
 *
 * The caller must set @c pCapabilities->sType to
 * @ref SR_TYPE_RUNTIME_CAPABILITIES before calling. The reported set
 * is fixed for a given runtime build and does not require the instance
 * to be initialized.
 *
 * @param[in]     instance       A valid instance handle.
 * @param[in,out] pCapabilities  Structure to fill. Must not be @c NULL
 *                               and its @c sType must be
 *                               @ref SR_TYPE_RUNTIME_CAPABILITIES.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pCapabilities is
 *         @c NULL or its @c sType is incorrect.
 *
 * @note Extension structures chained on @c pNext are filled in by a runtime
 *       that knows them and left untouched otherwise, so initialise them to
 *       "not supported" before the call. Known today:
 *       @c SrWeaverRoutingCapabilities (sr_weaver.h),
 *       @c SrDisplayBindingCapabilities (sr_display.h),
 *       @c SrLensBindingCapabilities (sr_lens.h),
 *       @c SrEyeTrackerBindingCapabilities (sr_eye_tracker.h) and
 *       @c SrDisplayUserPresenceCapabilities (sr_system.h).
 */
SrResult SR_CALL srGetRuntimeCapabilities(SrInstance             instance,
                                          SrRuntimeCapabilities* pCapabilities);

/**
 * @brief Query the state of the connection to the SR platform.
 *
 * Reports whether the instance can still reach the SR platform.  The
 * query is a cheap read of state the runtime already maintains -- it
 * performs no I/O and does not block -- so an application may poll it
 * once per frame.
 *
 * @ref SR_CONNECTION_STATE_DISCONNECTED is not terminal. After a lost
 * connection, for example an SR Service restart, the SDK reconnects in
 * the background, re-registers the instance's objects and then reports
 * @ref SR_CONNECTION_STATE_CONNECTED again. The application does not
 * need to act. Destroying the instance with @ref srDestroyInstance and
 * creating a new one with @ref srCreateInstance still works.
 *
 * @param[in]  instance  A valid instance handle. Must not be @c NULL.
 * @param[out] pState    Receives the current connection state. Must not
 *                       be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pState is @c NULL.
 *
 * @note An instance whose platform runs in-process -- created with
 *       @ref SR_NETWORK_MODE_STANDALONE and having fallen back to
 *       serving itself, or @ref SR_NETWORK_MODE_SERVER -- it has no
 *       connection to lose and always reports
 *       @ref SR_CONNECTION_STATE_CONNECTED.
 *
 * @note @ref SR_CONNECTION_STATE_RECONNECTING is reserved and never
 *       returned by this runtime. A reconnect in progress reports
 *       @ref SR_CONNECTION_STATE_DISCONNECTED.
 *
 * @note This is not a tracking-status query. A connected platform that
 *       currently sees no viewer still reports
 *       @ref SR_CONNECTION_STATE_CONNECTED; "eyes not tracked" is not a
 *       connection state.
 *
 * @see srCreateInstance
 * @see srDestroyInstance
 */
SrResult SR_CALL srInstanceGetConnectionState(SrInstance         instance,
                                              SrConnectionState* pState);

/**
 * @brief Query the identity of the current SR platform incarnation.
 *
 * The returned value names the platform *run* this instance is talking
 * to. It changes when the platform is replaced -- an SR Service
 * restart, a crash and relaunch, an upgrade -- and does not change for
 * any other reason. The intended use is to capture it once, right
 * after @ref srCreateInstance, and compare it later:
 *
 * @code
 * uint64_t startupId = 0;
 * bool haveStartupId =
 *     SR_SUCCEEDED(srGetPlatformInstanceId(instance, &startupId));
 * // ... later, e.g. once a second ...
 * uint64_t currentId = 0;
 * if (haveStartupId &&
 *     (SR_FAILED(srGetPlatformInstanceId(instance, &currentId)) ||
 *      currentId != startupId)) {
 *     // The platform was restarted; the instance reconnects to it on its own.
 * }
 * @endcode
 *
 * A different value -- or a failure where the first call succeeded --
 * means the platform restarted. The instance reconnects to the new
 * platform on its own (see @ref srInstanceGetConnectionState);
 * destroying and recreating it still works but is not required. If the
 * first call failed there is no id to compare against (for example the
 * SR Service or runtime predates this query), and a later failure says
 * nothing about a restart.
 *
 * This is an identity token, @b not a liveness signal. It says which
 * platform is out there, never whether this instance can still reach
 * it; for that use @ref srInstanceGetConnectionState.
 *
 * @param[in]  instance     A valid instance handle. Must not be @c NULL.
 * @param[out] pInstanceId  Receives the id, which is never 0 on success.
 *                          Set to 0 on
 *                          @ref SR_ERROR_RUNTIME_UNAVAILABLE. Must not
 *                          be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid
 *         handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pInstanceId is @c NULL.
 * @return @ref SR_ERROR_RUNTIME_UNAVAILABLE if no platform has
 *         published an id: no platform is running, it stopped cleanly,
 *         or it predates this API and never published one. Treat this
 *         the same as a changed id if an earlier call succeeded.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function, or does not provide it on this
 *         platform (only the Windows runtime does).  @p pInstanceId is not written.  Treat
 *         this like @ref SR_ERROR_RUNTIME_UNAVAILABLE: there is no id to
 *         compare against.
 *
 * @note An instance whose platform runs in-process -- created with
 *       @ref SR_NETWORK_MODE_STANDALONE and having fallen back to
 *       serving itself -- reports an id generated once when the
 *       instance was created. That platform lives and dies with the
 *       instance, so a per-instance id has exactly the right compare
 *       semantics: it is stable for as long as the instance exists and
 *       is never shared with another one.
 *
 * @note After a platform *crash* the last published id may linger until
 *       the platform next starts, so a call made in that window can
 *       still return the stale id. A restart always replaces it. Pair
 *       this query with @ref srInstanceGetConnectionState if a crash
 *       must be noticed immediately.
 *
 * @note Only the Windows runtime provides this function so far. On other
 *       platforms every caller, including an instance whose platform runs
 *       in-process, gets @ref SR_ERROR_FUNCTION_UNSUPPORTED.
 *
 * @note The id is read from the local machine. A client configured to
 *       use an SR Service on another host (the @c "Server IP" registry
 *       value) gets the id of the local SR Service, or
 *       @ref SR_ERROR_RUNTIME_UNAVAILABLE if none runs locally, not the
 *       id of the remote one.
 *
 * @see srInstanceGetConnectionState
 * @see srCreateInstance
 * @see srDestroyInstance
 */
SrResult SR_CALL srGetPlatformInstanceId(SrInstance instance,
                                         uint64_t*  pInstanceId);

/**
 * @brief Read the SDK's own clock.
 *
 * Returns microseconds since system start -- on Windows derived from
 * @c QueryPerformanceCounter. This is the clock the eye-tracking stack
 * timestamps samples in and predicts against: the same domain as
 * @ref SrEyePair::timeUs and as the target passed to
 * @ref srWeaverSetTargetTime.
 *
 * It exists so that an absolute time can be built without guessing at the
 * relationship between two clocks. A caller holding a measured interval --
 * say a predicted weave-to-scanout residual -- adds it to this value and
 * has a target the runtime interprets exactly as intended:
 *
 * @code
 * uint64_t now = 0;
 * srGetTimeUs(instance, &now);
 * srWeaverSetTargetTime(weaver, now + residualUs);
 * @endcode
 *
 * @warning This is @b not a wall clock. It has no relation to the Unix
 *          epoch, does not survive a reboot, and is not comparable across
 *          machines. Use it only for differences and for the SR APIs that
 *          name this domain; never persist it or send it to another host.
 *
 * @param[in]  instance  A valid instance handle. Must not be @c NULL.
 * @param[out] pNowUs    Receives the current time. Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS on success.
 * @return @ref SR_ERROR_HANDLE_INVALID if @p instance is not a valid handle.
 * @return @ref SR_ERROR_VALIDATION_FAILURE if @p pNowUs is @c NULL.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED if the installed runtime
 *         predates this function, or does not provide it on this
 *         platform (only the Windows runtime does today).
 *
 * @note The value is monotonic and never restarts while the machine is up,
 *       so it is safe to subtract two readings without checking for wrap.
 *
 * @see srWeaverSetTargetTime
 */
SrResult SR_CALL srGetTimeUs(SrInstance instance, uint64_t* pNowUs);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_instance */

#endif /* SR_INSTANCE_H */
