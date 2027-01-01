// SPDX-License-Identifier: GPL-3.0-or-later
// Adapted from Longshot qssr_stream.cpp. VIVR's ps5vk sets the compute
// registers on every dispatch. There is no RADV submit preamble here.
#pragma once
#include <stdint.h>
#include <string.h>

namespace vq
{
inline uint32_t length(uint32_t h) { return h == 0xffff1000u ? 1 : ((h >> 16) & 0x3fffu) + 2; }

// Keep inline constants in their original GPU-visible block. Copy only
// commands. Validate the entire stream before publishing any part of it.
inline bool inspect(const uint32_t *src, unsigned n, bool reset, unsigned &words, unsigned &dispatches,
                    unsigned *cursor = nullptr, bool autoExposure = false)
{
    words = dispatches = 0;
    if (cursor)
        *cursor = 0;
    if (n <= 40 || ((src[0] >> 8) & 255) != 0x10 || length(src[0]) <= 40 || length(src[0]) > n)
        return false;
    if (cursor)
        *cursor = 40;
    if ((src[40] & 1u) != unsigned(reset))
        return false;
    for (unsigned i = 0; i < n;)
    {
        if (cursor)
            *cursor = i;
        const unsigned size = length(src[i]), op = (src[i] >> 8) & 255;
        if ((src[i] >> 30) != 3 || size > n - i)
            return false;
        switch (op)
        {
        case 0x10:
            break;
        case 0x50:
            // VI SDK module, 13.60, 2026-12-31. Only its 2x auto-exposure
            // preamble has this seven-word DMA_DATA before the first dispatch.
            // Keep the command verbatim and the inline data at its original VA.
            if (!autoExposure || n != 12288 || src[0] != 0xc24a1000u ||
                i != 597 || words != 9 || dispatches || src[i] != 0xc0055000u)
                return false;
            words += size;
            break;
        case 0x15:
        case 0x37:
        case 0x46:
        case 0x49:
        case 0x58:
        case 0x63:
        case 0x76:
        case 0x79:
        case 0x93:
            if (size > 255)
                return false;
            dispatches += op == 0x15;
            words += size;
            break;
        default:
            return false;
        }
        i += size;
    }
    if (cursor)
        *cursor = n;
    return dispatches != 0;
}

// PPSA38500 01.002.001, fallback apply at VA 0x62eae60. The dispatch
// at +0xc01 uses the input grid. +0x17e9 and optional +0x1bee use
// the output grid, all with groups of eight. Decode exactly one span.
struct Plan
{
    unsigned at, restore, tail, first;
};
inline unsigned op(uint32_t h) { return h >> 30 == 2 ? 0x10 : (h >> 8) & 255; }
inline unsigned sizeOf(uint32_t h) { return h >> 30 == 2 ? 1 : length(h); }
inline bool shader(unsigned code) { return code == 0x63 || code == 0x76; }
inline bool plan(const uint32_t *p, unsigned n, bool extra, Plan &r, unsigned iw, unsigned ih, unsigned ow, unsigned oh)
{
    r = {};
    if (!n || n > 0x4000)
        return false;
    unsigned passes = 0, setup = 0;
    for (unsigned i = 0; i < n;)
    {
        const unsigned code = op(p[i]), k = sizeOf(p[i]);
        if (p[i] >> 30 < 2 || k > n - i)
            return false;
        // Never change a predicated range, a nested list or an unknown packet.
        switch (code)
        {
        case 0x15:
            if (k != 5 || (p[i] & 1u) || p[i + 1] != (passes ? (ow + 7) / 8 : (iw + 7) / 8) ||
                p[i + 2] != (passes ? (oh + 7) / 8 : (ih + 7) / 8) || p[i + 3] != 1 || !setup)
                return false;
            if (!passes)
                r.first = i;
            if (++passes == 2)
                r.at = i;
            setup = 0;
            break;
        case 0x63:
        case 0x76:
            if ((p[i] & 1) || (code == 0x63 ? k != 5 : k < 3))
                return false;
            if (passes < 2)
                r.restore += k;
            ++setup;
            break;
        // VI 01.002.001 on base 13.60, 2026-12-30: DMA_DATA and WAIT_REG_MEM
        // in the untouched setup ahead of the resolve. Never relocate DMA.
        case 0x50:
            if (passes >= 2 || k != 7)
                return false;
            break;
        case 0x3c:
            if (k != 7)
                return false;
            break;
        case 0x10:
        case 0x37:
        case 0x46:
        case 0x49:
        case 0x58:
        case 0x64:
        case 0x69:
        case 0x79:
        case 0x93:
        case 0x9f:
            break;
        default:
            return false;
        }
        if (r.at && i > r.at && code != 0x10)
            r.tail += k;
        i += k;
    }
    return passes == (extra ? 3u : 2u);
}

// Preserve all original data addresses, including data inside NOPs. The
// original second dispatch and suffix become one NOP. The replacement,
// original shader state, and executable suffix run in the reserved extension.
inline unsigned copyPackets(uint32_t *out, const uint32_t *p, unsigned n, bool stateOnly)
{
    unsigned used = 0;
    for (unsigned i = 0; i < n;)
    {
        const unsigned code = op(p[i]), k = sizeOf(p[i]);
        if (stateOnly ? shader(code) : code != 0x10)
        {
            memcpy(out + used, p + i, k * 4);
            used += k;
        }
        i += k;
    }
    return used;
}

// Only the two-grid DEV.7 stream may retire the first pass. Require
// the game's self-contained release/wait pairs, no executable suffix,
// and no predicated dispatches. Unknown streams keep preparation.
inline bool canSkipPrep(const uint32_t *p, unsigned n, const Plan &r)
{
    if (n != 97 || r.first != 48 || r.at != 92 || r.tail || op(p[0]) != 0x50 || sizeOf(p[0]) != 7)
        return false;
    unsigned i = 7;
    for (unsigned pass = 0; pass < 2; ++pass)
    {
        const unsigned codes[] = {0x49, 0x79, 0x3c, 0x79, 0x58, 0x63, 0x76, 0x15};
        const unsigned sizes[] = {8, 4, 7, 3, 8, 5, pass ? 4u : 6u, 5};
        const auto *release = p + i;
        for (unsigned j = 0; j < 8; ++j)
        {
            if (i + sizes[j] > n || op(p[i]) != codes[j] || sizeOf(p[i]) != sizes[j] || (p[i] & 1u))
                return false;
            if (j == 2 && ((release[2] & ~0x10000u) != 0x20000000u ||
                           ((p[i+1] & ~0x100u) != 0x13u && (p[i+1] & ~0x100u) != 0x15u) || p[i+2] != release[3] || p[i+3] != release[4] ||
                           (release[5] & p[i+5]) != p[i+4]))
                return false;
            i += sizes[j];
        }
    }
    return i == n;
}

enum class StockWork { ResolveOnly, SkipBoth, KeepBoth };
inline bool replace(uint32_t *p, unsigned n, bool extra, const uint32_t *work, unsigned words, uint32_t *extension,
                    unsigned room, unsigned iw, unsigned ih, unsigned ow, unsigned oh,
                    StockWork policy = StockWork::ResolveOnly)
{
    Plan r;
    if (!plan(p, n, extra, r, iw, ih, ow, oh) || !words || extension != p + n || words > room ||
        r.restore + r.tail > room - words)
        return false;
    if (policy == StockWork::SkipBoth && (extra || !canSkipPrep(p, n, r)))
        return false;
    if (policy == StockWork::KeepBoth && (extra || r.at + 5 != n))
        return false;
    memcpy(extension, work, words * 4);
    unsigned used = words + copyPackets(extension + words, p, r.at, true);
    used += copyPackets(extension + used, p + r.at + 5, n - r.at - 5, false);
    while (used < room)
        extension[used++] = 0xffff1000u;
    if (policy != StockWork::KeepBoth)
        p[r.at] = 0xc0001000u | ((n - r.at - 2) << 16);
    if (policy == StockWork::SkipBoth)
        p[r.first] = 0xc0031000u;
    return true;
}

inline bool surface(const uint32_t *d, unsigned w, unsigned h, unsigned fmt)
{
    return (d[0] || (d[1] & 255)) && (d[3] >> 28) == 9 && ((d[1] >> 20) & 511) == fmt &&
           ((d[1] >> 30) | ((d[2] & 0x3fff) << 2)) == w - 1 && ((d[2] >> 14) & 0x3fff) == h - 1;
}
inline bool sameBase(const uint32_t *a, const uint32_t *b) { return a[0] == b[0] && ((a[1] ^ b[1]) & 255) == 0; }
inline bool surfaces(const uint32_t in[3][8], const uint32_t *uav, const uint32_t *srv, unsigned iw, unsigned ih,
                     unsigned ow, unsigned oh, bool history = false)
{
    if (!surface(in[0], iw, ih, 0x1d) || !surface(in[1], iw, ih, 0x16) || !surface(in[2], iw, ih, 0x47))
        return false;
    // VI 01.002.001 on base 13.60 (2026-12-31). The scene is tiled
    // mode 27. Both alternating 1440p history pairs use mode 1. Only
    // the copy shader can write them, through the actual history UAV.
    const bool layoutOK = uav[3] == 0x91b00fac || (history && uav[3] == 0x90100fac);
    if (!surface(uav, ow, oh, 0x47) || !surface(srv, ow, oh, 0x47) || !sameBase(uav, srv) || !layoutOK ||
        srv[3] != uav[3] || uav[4] || srv[4] || (uav[5] & 0xf0u) || (srv[5] & 0xf0u) || uav[6] || uav[7] || srv[6] ||
        srv[7])
        return false;
    for (unsigned i = 0; i < 3; ++i)
        if (sameBase(in[i], uav))
            return false;
    return true;
}
// PSML uses the opposite projection multiplier to the fallback TAA
// renderer in 01.002.001. Its recorder forwards the sample in pixels.
inline float dispatchJitter(float sample, bool match) { return match ? -sample : sample; }
inline unsigned options(bool reversed, bool exposure, float sharpness)
{
    return (reversed ? 1u : 0u) | (exposure ? 2u : 0u) | (sharpness > 0.f ? 8u : 0u);
}
// Only try subsets of requested optional effects. Keep the exact
// depth convention even when the only remaining option is reversed Z.
inline unsigned effectSubset(unsigned requested, unsigned attempt)
{
    const unsigned optional = requested & 10u;
    if (!attempt)
        return requested;
    if (optional == 10u && attempt < 3)
        return requested & ~(attempt == 1 ? 2u : 8u);
    return requested & ~10u;
}
// Kind 4 as used by QSSR Bridge (agent/qssr.c, c1bce81).
// The working extent is a limit, separate from the active dispatch rectangle.
struct ContextSettings
{
    uint32_t kind;
    uint16_t width, height;
    int32_t option;
    uint8_t enabled, reserved[19];
};
static_assert(sizeof(ContextSettings) == 32);
inline unsigned planeBytes(unsigned pixels, bool direct, bool hybrid)
{
    return pixels * (hybrid ? 4u : direct ? 0u : 16u);
}
inline bool stockMask(bool enabled, bool masks, bool previous, bool consecutive)
{
    return enabled && masks && previous && !consecutive;
}
inline bool historyPair(const uint32_t in[3][8], const uint32_t *scene, const uint32_t *uav, const uint32_t *srv,
                        unsigned iw, unsigned ih, unsigned ow, unsigned oh)
{
    return surface(scene, ow, oh, 0x47) && scene[3] == 0x91b00fac &&
           surfaces(in, uav, srv, iw, ih, ow, oh, true) && !sameBase(scene, uav) &&
           scene[2] == uav[2] && !memcmp(scene + 4, uav + 4, 4 * sizeof(uint32_t)) &&
           !memcmp(uav + 2, srv + 2, 6 * sizeof(uint32_t));
}
} // namespace vq
