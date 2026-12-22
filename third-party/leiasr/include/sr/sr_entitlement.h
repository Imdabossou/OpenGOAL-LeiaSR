/**
 * @file sr_entitlement.h
 * @brief Hardware entitlement: unwrap a key only while a genuine Leia display is connected.
 *
 * An application ships a secret ("pepper", 1..255 bytes) wrapped under a key-encryption key
 * (KEK) that only the SR Service holds.  @ref srUnwrapEntitlementKey asks the SR Service to
 * unwrap it; the service answers only while it has a connected Leia display controller (FPC)
 * that completed mutual authentication with it, and returns the pepper sealed to a one-time
 * X25519 key the application generated for that call, so the pepper never crosses the local
 * socket in the clear.  Wrapped blobs are made offline with @c sr-entitlement-wrap.
 *
 * @section entitlement_threat Threat model
 *
 * The gate means exactly "this PC currently has a genuine, authenticated Leia display".  It
 * does not identify the calling application: ANY local process on such a PC can obtain the
 * pepper, as can anyone who can read the application's memory after it has.  It stops the
 * secret from being usable on a PC without a Leia display (e.g. a copied installation), not
 * on one with it.
 *
 * @section entitlement_wire Wire format v1
 *
 * WRAPPED BLOB (the input, @c pWrapped):
 * @code
 *   "SRKW"(4) | ver=0x01(1) | key_id u32 LE(4) | iv(12) | ct | tag(16)
 *   ChaCha20-Poly1305 IETF, key = KEK, aad = the 9-byte header, pt = pepper (1..255 bytes)
 * @endcode
 * A @c key_id with the top bit set is the TEST key space: only non-production SR runtimes
 * unwrap it, with a published test KEK.  Production runtimes unwrap only production key ids.
 *
 * SEALED REPLY (the output, @c pSealed):
 * @code
 *   ver=0x01(1) | server_eph_pk(32) | ct | tag(16)
 *   shared = X25519(server_eph_sk, clientPublicKey)      (all-zero results are rejected)
 *   k      = HKDF-SHA256(ikm = shared, salt = nonce,
 *                        info = "LeiaSR-entitlement-v1" || clientPublicKey || server_eph_pk)
 *   ChaCha20-Poly1305 IETF, key = k, iv = 12 zero bytes, aad = 0x01 || nonce || key_id u32 LE
 *   pt = nonce || key_id u32 LE || pepper_len u8 || pepper
 * @endcode
 * The caller opens it with its one-time X25519 secret key and must check that the decrypted
 * nonce and key id are the ones it asked for.  The sealed size is always the wrapped size + 33.
 *
 * @copyright Copyright (c) Leia Inc. All rights reserved.
 */

/**
 * @defgroup sr_c_entitlement Entitlement
 * @ingroup sr_c_api
 * @brief Hardware entitlement: unwrap a key only while a genuine Leia display is connected.
 * @{
 */

#ifndef SR_ENTITLEMENT_H
#define SR_ENTITLEMENT_H
#include <stdint.h>

#include "sr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @struct SrEntitlementUnwrapInfo
 * @brief One unwrap request for @ref srUnwrapEntitlementKey.
 *
 * In C++ @c sType defaults to @ref SR_TYPE_ENTITLEMENT_UNWRAP_INFO; in C use the like-named
 * function-style macro, e.g.
 * @code SrEntitlementUnwrapInfo info = SrEntitlementUnwrapInfo(.pWrapped = blob, .wrappedSize = n); @endcode
 */
typedef struct SrEntitlementUnwrapInfo {
#ifdef __cplusplus
    /** Structure type tag.  @ref SR_TYPE_ENTITLEMENT_UNWRAP_INFO. */
    SrStructureType sType = SR_TYPE_ENTITLEMENT_UNWRAP_INFO;
    /** Pointer to an extension structure, or @c NULL. */
    const void*     pNext = nullptr;
    /** The wrapped blob (wire format v1, 38..292 bytes). */
    const uint8_t*  pWrapped = nullptr;
    /** Size of @c pWrapped in bytes. */
    uint32_t        wrappedSize = 0;
    /** The caller's X25519 public key, freshly generated for this one call. */
    uint8_t         clientPublicKey[32] = {};
    /** 16 random bytes, fresh for this call; bound into the sealed reply. */
    uint8_t         nonce[16] = {};
#else
    SrStructureType sType;
    const void*     pNext;
    const uint8_t*  pWrapped;
    uint32_t        wrappedSize;
    uint8_t         clientPublicKey[32];
    uint8_t         nonce[16];
#endif
} SrEntitlementUnwrapInfo;

#if !defined(__cplusplus)
/**
 * @def SrEntitlementUnwrapInfo
 * @brief Compound literal of @ref SrEntitlementUnwrapInfo with @c sType set and every other
 *        field zero unless named (C only).
 */
#define SrEntitlementUnwrapInfo(...)                            \
    (SrEntitlementUnwrapInfo){                                  \
        .sType       = SR_TYPE_ENTITLEMENT_UNWRAP_INFO,         \
        .pNext       = NULL,                                    \
        __VA_ARGS__                                             \
    }
#endif

/**
 * @brief Ask the SR Service to unwrap an entitlement key, sealed to the caller.
 *
 * Works headless: an instance created in the default (service) mode is enough, with no
 * window, display or weaver.  Synchronous; it waits up to about two seconds for the service.
 *
 * Two-call pattern: with @p pSealed == @c NULL, @p *pSealedSize receives the required size
 * (wrappedSize + 33) and the call returns @ref SR_SUCCESS without contacting the service.
 *
 * @param[in]  instance        A valid instance.
 * @param[in]  pInfo           The request.  Must not be @c NULL.
 * @param[out] pSealed         Receives the sealed reply, or @c NULL to query its size.
 * @param[in]  sealedCapacity  Size of @p pSealed in bytes.
 * @param[out] pSealedSize     Receives the size of the sealed reply.  Must not be @c NULL.
 *
 * @return @ref SR_SUCCESS: @p pSealed holds the sealed reply (or, for @c NULL, the size).
 * @return @ref SR_ERROR_NOT_ENTITLED: the SR Service has no connected FPC that passed mutual
 *         authentication; or it holds no KEK for the blob's key id (unknown id, a TEST blob on
 *         a production runtime, a production blob on a non-production one); or the blob does
 *         not open under that KEK.
 * @return @ref SR_ERROR_VALIDATION_FAILURE: a @c NULL or malformed argument (wrong @c sType,
 *         not a v1 blob, a low-order client key), or @p sealedCapacity too small -- then
 *         @p *pSealedSize holds the required size.
 * @return @ref SR_ERROR_RUNTIME_UNAVAILABLE: no SR Service to ask (an in-process platform), or
 *         a service that did not answer (e.g. one that predates this function).
 * @return @ref SR_ERROR_PLATFORM_DISCONNECTED: the connection to the SR Service is down.
 * @return @ref SR_ERROR_FUNCTION_UNSUPPORTED: the installed runtime predates this function
 *         (returned by the loader, also for a @c NULL @p instance, so it can be probed).
 * @return @ref SR_ERROR_HANDLE_INVALID: @p instance is @c NULL on a runtime that has it.
 */
SrResult SR_CALL srUnwrapEntitlementKey(SrInstance                     instance,
                                        const SrEntitlementUnwrapInfo* pInfo,
                                        uint8_t*                       pSealed,
                                        uint32_t                       sealedCapacity,
                                        uint32_t*                      pSealedSize);

#ifdef __cplusplus
}
#endif

/** @} */ /* sr_c_entitlement */

#endif /* SR_ENTITLEMENT_H */
