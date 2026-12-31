/* SPDX-License-Identifier: GPL-3.0-or-later
 * Version identification from Clippy95/VI.QSSR, 1ac5d6a, per-version game headers.
 * Compare all three read-only signatures before any version-specific operation. */
#pragma once
#include "../vi_titles.h"
struct vi_signature { uint32_t rva; uint8_t bytes[16]; };
struct vi_release { enum vi_build build; struct vi_signature signatures[3]; };
static const struct vi_release vi_releases[] = {
    {VI_002, {
        {0x4366790, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x53, 0x50, 0x44, 0x8b, 0x37, 0x48, 0x89, 0xf3}},
        {0x62E6C60, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x81, 0xec}},
        {0x0A27D20, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x56, 0x53, 0x0f, 0xb6, 0x47, 0x1c, 0x48, 0x83, 0xf8, 0x28, 0x0f}},
    }},
    {VI_003, {
        {0x421AF88, {0xe8, 0x53, 0xb5, 0xca, 0x04, 0xe8, 0x7e, 0x50, 0xde, 0xfb, 0x44, 0x89, 0xf7, 0x4c, 0x89, 0xfe}},
        {0x14CA532, {0x80, 0x3d, 0xe7, 0xb8, 0x1e, 0x0d, 0x00, 0x75, 0x16, 0x80, 0x3d, 0x70, 0xa8, 0x1a, 0x0d, 0x00}},
        {0x5D32E7A, {0x48, 0x8b, 0x05, 0xaf, 0xfc, 0x54, 0x06, 0x48, 0x85, 0xc0, 0x0f, 0x84, 0x35, 0x0a, 0x00, 0x00}},
    }},
};

typedef int (*vi_reader)(int, uintptr_t, void *, size_t);
/* 0 means the executable is not mapped yet. -1 means no unambiguous
 * match. Positive values identify the version, not approval to run. */
static inline int vi_identify(int pid, uintptr_t base, vi_reader read_bytes) {
    static const uint8_t zero[16] = {0};
    int pending = 0, match = 0;
    for (size_t i = 0; i < sizeof(vi_releases)/sizeof(vi_releases[0]); ++i) {
        int ok = 1;
        for (size_t j = 0; j < 3; ++j) {
            const struct vi_signature *sig = &vi_releases[i].signatures[j];
            uint8_t got[16];
            if (read_bytes(pid, base + sig->rva, got, sizeof got) || !memcmp(got, zero, sizeof got)) {
                pending = 1;
                ok = 0;
                break;
            }
            if (memcmp(got, sig->bytes, sizeof got)) {
                ok = 0;
                break;
            }
        }
        if (ok) {
            if (match) return -1;
            match = vi_releases[i].build;
        }
    }
    return match ? match : pending ? 0 : -1;
}
