#ifndef HASH_H_
#define HASH_H_

#include <string.h>
#include <stdint.h>
#include <stdio.h>

#define S3DH1(s,i,x)    (x*65599u+(uint8_t)s[(i)<strlen(s)?strlen(s)-1-(i):strlen(s)])  /**< @brief DO NOT USE! INTERNAL USAGE ONLY! */
#define S3DH4(s,i,x)    S3DH1(s,i,S3DH1(s,i+1,S3DH1(s,i+2,S3DH1(s,i+3,x))))             /**< @brief DO NOT USE! INTERNAL USAGE ONLY! */
#define S3DH16(s,i,x)   S3DH4(s,i,S3DH4(s,i+4,S3DH4(s,i+8,S3DH4(s,i+12,x))))            /**< @brief DO NOT USE! INTERNAL USAGE ONLY! */
#define S3DH64(s,i,x)   S3DH16(s,i,S3DH16(s,i+16,S3DH16(s,i+32,S3DH16(s,i+48,x))))      /**< @brief DO NOT USE! INTERNAL USAGE ONLY! */
#define S3DH256(s,i,x)  S3DH64(s,i,S3DH64(s,i+64,S3DH64(s,i+128,S3DH64(s,i+192,x))))    /**< @brief DO NOT USE! INTERNAL USAGE ONLY! */

/**
 * @brief Used for hashing shader input names.
 * @see Synesthesia3D::ShaderInput::GetInputHandleByNameHash()
 */
#define S3DHASH(s)      ((uint32_t)(S3DH256(s,0,0)^(S3DH256(s,0,0)>>16)))

#endif // HASH_H_
