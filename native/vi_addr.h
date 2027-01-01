/* vi_addr.h - GTA VI's addresses for the two supported executables, 01.002.001 and 01.003.001 (2027-01-01).
 *
 * One payload and one module serve both. Every game address is written as VI_A(its 01.002.001 value, its 01.003.001
 * value) where it is used, and VI_IS_003 says which one this game process needs: in the loader a variable, set by
 * one_patch_game from the executable's own code (vi_build.h vi_identify) before anything is read or written; in the
 * module a function (lsfg_test.cpp vi_003). All values are ELF virtual addresses; the image base is added by the user.
 * Never use one in a static initialiser of the loader: the version is not known yet then.
 *
 * Two areas moved as a whole between the versions, so places of ours in them are given once:
 *   the code padding   0x8f69300..0x8f6c000  ->  0x8ec9300..0x8ecc000   VI_PAD
 *   our .bss tail      0xe7c5fa0..0xe7c8000  ->  0xe6e1fa0..0xe6e4000   VI_TAIL
 * The free .bss below reg_shared is shorter in 01.003.001 (it starts at 0xe6e1da8, 01.002.001's at 0xe7c54e8), so the
 * published upscaler inputs sit closer to the slots there: 0xe6e1e20, between what Leonida 3.4.0 keeps at 0xe6e1e00
 * (24 bytes) and at 0xe6e1f00.
 * Where each 01.003.001 value comes from: docs/vi-01.003.001.md. */
#pragma once
#include <stdint.h>

#ifndef VI_IS_003
#ifdef VI_ADDR_SHARED /* the one payload's parts (native/one): ps5fg.c has the variable */
extern int g_vi_003;
#else
static int g_vi_003 __attribute__((unused)) = 0; /* a payload of its own: 01.002.001 */
#endif
#define VI_IS_003 g_vi_003
#endif

#define VI_A(v002, v003) (VI_IS_003 ? (v003) : (v002))
#define VI_PAD_SHIFT 0xa0000u
#define VI_TAIL_SHIFT 0xe4000u
#define VI_PAD(va002) ((va002) - (VI_IS_003 ? VI_PAD_SHIFT : 0u))
#define VI_TAIL(va002) ((va002) - (VI_IS_003 ? VI_TAIL_SHIFT : 0u))

#define VI_PUB_002 0xe7c5500u /* mvview.inc's mv_pub, VI_PUB_LEN bytes */
#define VI_PUB_003 0xe6e1e20u
#define VI_PUB_LEN 0xd8u
#define VI_VA_PUB VI_A(VI_PUB_002, VI_PUB_003)
#define VI_TAIL_FIRST 0xe7c5fa0u /* the lowest of our slots behind it (menu.inc's script tick), 01.002.001's address */
#define VI_EBOOT_END_002 0xe7c8000u
#define VI_VA_EBOOT_END VI_TAIL(VI_EBOOT_END_002)

#ifdef __cplusplus
#define VI_STATIC_ASSERT static_assert
#else
#define VI_STATIC_ASSERT _Static_assert
#endif
VI_STATIC_ASSERT(VI_PUB_002 + VI_PUB_LEN <= VI_TAIL_FIRST && VI_PUB_003 + VI_PUB_LEN <= 0xe6e1f00u &&
                     0xe6e1f00u <= VI_TAIL_FIRST - VI_TAIL_SHIFT && VI_PUB_003 >= 0xe6e1e18u,
                 "the published inputs run into our slots");
