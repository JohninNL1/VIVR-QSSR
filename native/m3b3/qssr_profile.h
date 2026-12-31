#pragma once
/* Persisted base PS5 profile values. The QSSR number names the game rate in the menu. */
enum { VR_STOCK, VR_60, VR_QSSR_60, VR_QSSR_40, VR_PROFILE_COUNT };
/* Shared by the loader, menu and graphics reset. Explicit STOCK is 0. */
#define VR_PROFILE_DEFAULT VR_QSSR_40
#define VR_PROFILE_FLAG VIVR_DIR "ps5-fg-vr-profile"
#define VR_RENDER_FLAG VIVR_DIR "ps5-fg-vr-qssr-render"
#define VR_TARGET_FLAG VIVR_DIR "ps5-fg-vr-qssr-target"
#define VR_GEN_FLAG VIVR_DIR "ps5-fg-vr-qssr-gen"
#define VR_900_HD_ID "res-qssr-900hd"
#define VR_40_FG_FLAG VIVR_DIR "ps5-fg-vr-qssr-fg"
#define VR_720_X2_ID "res-qssr-720x2"
enum { VR_GEN_OFF, VR_GEN_BLEND, VR_GEN_WARP };
#define VR_GEN_DEFAULT VR_GEN_BLEND
enum { VR_FG_4K, VR_FG_1440, VR_FG_DIRECT };
#define VR_40_ID "fps-vr40"
#define VR_40_TV_ID "fps-vr40-tv"
static inline int vr_profile_supported(unsigned fw, long long bytes)
{
    return (fw & 0xffff0000u) == 0x13600000u && bytes >= (8LL << 30) && bytes < (13056LL << 20);
}
/* FW 13.60 at Home, 2026-12-31: the resident launcher sees zero
 * direct memory until a title is present. Zero permits waiting only.
 * one_patch_game requires a positive base-model reading before work. */
static inline int vr_profile_can_arm(unsigned fw, long long bytes)
{
    return (fw & 0xffff0000u) == 0x13600000u && (bytes == 0 || vr_profile_supported(fw, bytes));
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
    return profile > VR_STOCK && profile < VR_PROFILE_COUNT;
}
/* Latch the two sizes before confirming cadence. A timing fallback cannot
 * change the renderer's already selected scene or motion-vector size. */
typedef struct { unsigned iw, ih, ow, oh; } vr_scene_size;
static inline vr_scene_size vr_scene_for(int profile, unsigned render, unsigned target)
{
    const vr_scene_size baseline = {1984, 1116, 2560, 1440};
    if (!vr_profile_qssr(profile))
        return baseline;
    if (render != 720 && render != 900 && render != 1116)
        render = profile == VR_QSSR_40 ? 720 : target == 1080 ? 900 : 1116;
    if (render == 1116)
        return baseline;
    const vr_scene_size scene = {render * 16u / 9u, render,
                                 target == 1080 ? 1920u : 2560u, target == 1080 ? 1080u : 1440u};
    return scene;
}
static inline int vr_gen_for(int profile, int requested)
{
    if (!vr_profile_qssr(profile))
        return VR_GEN_BLEND;
    return requested == VR_GEN_OFF || requested == VR_GEN_WARP ? requested : VR_GEN_BLEND;
}
static inline int vr_fg_path(int profile, vr_scene_size scene, int requested, int verified)
{
    if (!verified || !vr_profile_qssr(profile) || scene.ih != 720 || scene.oh != 1440)
        return VR_FG_4K;
    return requested == VR_FG_DIRECT || requested == VR_FG_1440 ? requested : VR_FG_4K;
}
static inline int vr_fg_block(int path, int stereo, int classic, unsigned w, unsigned h)
{
    return stereo && classic && w == 1280 && h == 720 ? path : VR_FG_4K;
}
static inline unsigned vr_fg_resolves(int path, unsigned gens)
{
    return path == VR_FG_DIRECT ? 0u : gens;
}
/* Half-rate Hmd2 has 60 application slots. A held pair never runs another
 * eye warp. With generation off the 40 fps game supplies two of three slots. */
static inline int vr_profile_repeat(int profile, int gen, unsigned long long frame)
{
    if (!vr_profile_qssr(profile) || gen != VR_GEN_OFF)
        return 0;
    return profile == VR_QSSR_40 ? frame % 3u == 2u : (frame & 1u) == 0;
}
static inline unsigned vr_profile_times(int profile, int gen, unsigned phase, float *t)
{
    if (gen == VR_GEN_OFF) {
        t[0] = 1.0f;
        return 1;
    }
    /* 40 to 60: sample 16.67, 33.33 and 50 ms across two 25 ms intervals.
     * Each block only has one interpolation. Every other endpoint is shown. */
    if (profile == VR_QSSR_40) {
        t[0] = phase & 1u ? 1.0f / 3.0f : 2.0f / 3.0f;
        t[1] = 1.0f;
        return 1u + (phase & 1u);
    }
    t[0] = 0.5f;
    t[1] = 1.0f;
    return 2;
}
/* Same local-clock freshness rule as Ghostlight's density gaze. */
typedef struct { unsigned long long stamp, changed; } vr_gaze_clock;
static inline int vr_gaze_fresh(vr_gaze_clock *clock, unsigned long long stamp, unsigned long long now)
{
    if (!stamp)
        return 0;
    if (clock->stamp != stamp) {
        clock->stamp = stamp;
        clock->changed = now;
    }
    return now >= clock->changed && now - clock->changed < 50000u;
}
/* Fractional microseconds carry across slots. Skip missed deadlines
 * instead of submitting a burst after a stall. */
static inline unsigned long long vr_next_slot(unsigned long long due, unsigned long long now, unsigned *carry)
{
    if (now > due && now - due >= 16667u) {
        due = now;
        *carry = 0;
    }
    *carry += 40u;
    const unsigned step = 16666u + *carry / 60u;
    *carry %= 60u;
    return due + step;
}
