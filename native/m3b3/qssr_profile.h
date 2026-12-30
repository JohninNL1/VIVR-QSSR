#pragma once
/* Persisted menu values. The last profile names the game rate, the
 * earlier two name the number of unique pairs presented per second. */
enum { VR_STOCK, VR_60, VR_QSSR_60, VR_QSSR_40, VR_PROFILE_COUNT };
#define VR_PROFILE_FLAG VIVR_DIR "ps5-fg-vr-profile"
#define VR_40_ID "fps-vr40"
#define VR_40_TV_ID "fps-vr40-tv"
static inline int vr_profile_supported(unsigned fw, long long bytes)
{
    return (fw & 0xffff0000u) == 0x13600000u && bytes >= (8LL << 30) && bytes < (13056LL << 20);
}
static inline int vr_profile_select(int eligible, int vr, int requested)
{
    return eligible && vr && requested > VR_STOCK && requested < VR_PROFILE_COUNT ? requested : VR_STOCK;
}
static inline int vr_profile_confirm(int profile, int applied, int dynamic_step)
{
    return profile == VR_QSSR_40 && !(applied && dynamic_step) ? VR_QSSR_60 : profile;
}
static inline int vr_profile_qssr(int profile)
{
    return profile == VR_QSSR_60 || profile == VR_QSSR_40;
}
static inline unsigned vr_profile_fps(int profile)
{
    return profile == VR_QSSR_40 ? 40u : 30u;
}
static inline int vr_profile_half_rate(int profile)
{
    return profile == VR_60 || profile == VR_QSSR_60;
}
static inline int vr_profile_repeat(int profile, unsigned long long refresh)
{
    return vr_profile_half_rate(profile) && (refresh & 1u) == 0;
}
static inline unsigned vr_profile_times(int profile, float *t)
{
    if (profile == VR_QSSR_40) {
        t[0] = 1.0f / 3.0f;
        t[1] = 2.0f / 3.0f;
        t[2] = 1.0f;
        return 3;
    }
    t[0] = 0.5f;
    t[1] = 1.0f;
    return 2;
}
