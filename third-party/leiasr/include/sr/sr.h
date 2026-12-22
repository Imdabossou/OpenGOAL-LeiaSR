/**
 * @file sr.h
 * @brief Single-include master header for the SR C99 API.
 *
 * Including this header brings in all platform-agnostic SR API
 * declarations: types, result codes, version macros, instance
 * management, display queries, eye and hand tracking, gesture
 * recognition, weaving, lens control, system events, logging, and the
 * loader dispatch table.
 *
 * @note The graphics-API extension headers are included indirectly,
 *       through @c sr_loader.h, because the dispatch table names their
 *       types: @c sr_gl.h and @c sr_vk.h on every platform, and
 *       @c sr_dx11.h / @c sr_dx12.h on Windows. @c sr_gl.h and
 *       @c sr_vk.h use their own opaque handle typedefs and include no
 *       OpenGL or Vulkan header; @c sr_dx11.h and @c sr_dx12.h include
 *       @c <d3d11.h> and @c <d3d12.h>.  Code that uses one backend should
 *       still include its extension header explicitly:
 *       - @c sr_dx11.h for Direct3D 11
 *       - @c sr_dx12.h for Direct3D 12
 *       - @c sr_gl.h   for OpenGL
 *       - @c sr_vk.h   for Vulkan
 *
 * @copyright Copyright (c) 2026 Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_api C API
 * @brief The SR C99 API, one module per sr_*.h header. Include sr.h for all of it.
 */

#ifndef SR_H
#define SR_H

/* Platform detection, calling conventions, native handle types */
#include "sr_platform.h"

/* Version packing macros and the current API version constant */
#include "sr_version.h"

/* Result codes, SR_SUCCEEDED / SR_FAILED macros, srResultToString */
#include "sr_result.h"

/* Fundamental types, opaque handles, extensible structure base */
#include "sr_types.h"

/* Instance lifecycle: creation, initialization, destruction */
#include "sr_instance.h"

/* Display discovery and property queries */
#include "sr_display.h"

/* Eye tracking: creation, prediction, asynchronous callbacks */
#include "sr_eye_tracker.h"

/* Hand tracking: creation, callback registration, hand pose data */
#include "sr_hand_tracker.h"

/* Gesture recognition from hand-pose data */
#include "sr_gesture.h"

/* Graphics-agnostic weaver (interlacing) operations */
#include "sr_weaver.h"

/* Switchable lens control */
#include "sr_lens.h"

/* System event monitoring */
#include "sr_system.h"

/* SDK logging configuration and injection */
#include "sr_log.h"

/* Hardware entitlement: FPC-gated key unwrap */
#include "sr_entitlement.h"

/* Loader dispatch table, extension discovery, error reporting */
#include "sr_loader.h"

#endif /* SR_H */
