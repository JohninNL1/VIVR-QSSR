#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* VI.QSSR 1ac5d6a game_build.h. Title and executable version are independent. */
#define VI_TITLE_01547 "PPSA01547"
#define VI_TITLE_38500 "PPSA38500"
#define VI_VERSION_2 "01.002.001"
#define VI_VERSION_3 "01.003.001"
static inline const char *vi_title(const void *info, size_t n) {
    const unsigned char *p = (const unsigned char *)info;
    for (size_t i = 0; i + 9 <= n; ++i) {
        if (i + 9 < n && p[i + 9] != 0)
            continue;
        if (!memcmp(p + i, VI_TITLE_01547, 9))
            return VI_TITLE_01547;
        if (!memcmp(p + i, VI_TITLE_38500, 9))
            return VI_TITLE_38500;
    }
    return NULL;
}
enum vi_build { VI_UNKNOWN, VI_002, VI_003 };
static inline enum vi_build vi_version(const char *v) {
    if (v && !strcmp(v, VI_VERSION_2)) return VI_002;
    if (v && !strcmp(v, VI_VERSION_3)) return VI_003;
    return VI_UNKNOWN;
}
static inline const char *vi_build_name(enum vi_build build) {
    return build == VI_002 ? VI_VERSION_2 : build == VI_003 ? VI_VERSION_3 : "unknown";
}
/* Detection alone does not provide the addresses for VIVR's camera and
 * frame generator. Never route a different build to the 01.002.001 table. */
static inline int vi_has_vr_profile(enum vi_build build) { return build == VI_002; }
