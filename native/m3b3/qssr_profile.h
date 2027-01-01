#pragma once
/* Persisted QSSR profile values. The QSSR number names the game rate in the menu. */
enum { VR_STOCK, VR_60, VR_QSSR_60, VR_QSSR_40, VR_PROFILE_COUNT };
/* VR_STOCK is the original Pro scheduler internally. Legacy 0/1 rate files map to QSSR 30. */
#define VR_PROFILE_DEFAULT VR_QSSR_40
#define VR_UNAVAILABLE_FILE VIVR_DIR "ps5-fg-vr-unavailable"
#define VR_MODULE_FILE VIVR_DIR "libScePsmlMfsr2b.prx"
#define VR_PROFILE_FLAG VIVR_DIR "ps5-fg-vr-profile"
#define VR_RENDER_FLAG VIVR_DIR "ps5-fg-vr-qssr-render"
#define VR_TARGET_FLAG VIVR_DIR "ps5-fg-vr-qssr-target"
#define VR_GEN_FLAG VIVR_DIR "ps5-fg-vr-qssr-gen"
#define VR_900_HD_ID "res-qssr-900hd"
#define VR_40_FG_FLAG VIVR_DIR "ps5-fg-vr-qssr-fg"
/* Base QSSR picture controls, latched at launch. */
#define VR_Q_WORK VIVR_DIR "ps5-fg-vr-qssr-work"
#define VR_Q_MASK VIVR_DIR "ps5-fg-vr-qssr-mask"
#define VR_900_ID "res-qssr-900"
#define VR_1116_ID "res-qssr-1116"
enum { VR_WORK_FULL, VR_WORK_1080, VR_WORK_INPUT };
#define VR_Q_QUALITY VIVR_DIR "ps5-fg-vr-qssr-quality"
#define VR_Q_MIP VIVR_DIR "ps5-fg-vr-qssr-mip"
#define VR_Q_EXPOSURE VIVR_DIR "ps5-fg-vr-qssr-exposure"
#define VR_Q_DETAIL VIVR_DIR "ps5-fg-vr-qssr-detail"
#define VR_Q_EYE VIVR_DIR "ps5-fg-vr-qssr-eye"
#define VR_Q_JITTER VIVR_DIR "ps5-fg-vr-qssr-jitter"
#define VR_Q_INPUT VIVR_DIR "ps5-fg-vr-qssr-input"
#define VR_Q_HISTORY VIVR_DIR "ps5-fg-vr-qssr-history"
enum { VR_MIP_STOCK, VR_MIP_BALANCED, VR_MIP_AUTO };
enum { VR_INPUT_LINEAR, VR_INPUT_REVERSED, VR_INPUT_NATIVE, VR_INPUT_HYBRID };
#define VR_720_X2_ID "res-qssr-720x2"
#define VR_720_X3_ID "res-qssr-720x3"
/* PS5_QSSRProbe on base hardware, 2026-12-30: profile 0, 3840x2160,
 * both colour spaces. 162.5625 MiB aligned to 64 KiB. */
#define VR_QSSR_4K_BYTES 0x0a290000ULL
enum { VR_TARGET_1440, VR_TARGET_1080, VR_TARGET_4K, VR_TARGET_COUNT };
/* The menu's input rows are AUTO, 720, 900 and 1116, in that order.
 * The last changed row wins. Prefer the explicit input on file conflicts. */
static inline int vr_target_for_input(int input, int output)
{
    if ((output == VR_TARGET_1080 && input == 3) || (output == VR_TARGET_4K && input > 1))
        return VR_TARGET_1440;
    return output;
}
static inline int vr_input_for_target(int input, int output)
{
    if (output == VR_TARGET_4K && input > 1)
        return 1;
    return output == VR_TARGET_1080 && input == 3 ? 2 : input;
}
enum { VR_GEN_OFF, VR_GEN_BLEND, VR_GEN_WARP };
#define VR_GEN_DEFAULT VR_GEN_BLEND
enum { VR_FG_4K, VR_FG_1440, VR_FG_DIRECT };
#define VR_40_ID "fps-vr40"
#define VR_40_TV_ID "fps-vr40-tv"
/* Original VIVR's 13.60 budgets: 12438 MiB on Base, 13654 MiB on Pro.
 * Home may report zero. Only the game-side reading can authorize work. */
enum { VR_MODEL_UNKNOWN, VR_MODEL_BASE, VR_MODEL_PRO };
static inline int vr_model(long long bytes)
{
    if (bytes < (8LL << 30) || bytes > (16LL << 30))
        return VR_MODEL_UNKNOWN;
    return bytes < (13056LL << 20) ? VR_MODEL_BASE : VR_MODEL_PRO;
}
static inline int vr_profile_supported(unsigned fw, long long bytes)
{
    return (fw & 0xffff0000u) == 0x13600000u && vr_model(bytes) != VR_MODEL_UNKNOWN;
}
static inline int vr_profile_can_arm(unsigned fw, long long bytes)
{
    return (fw & 0xffff0000u) == 0x13600000u && (bytes == 0 || vr_profile_supported(fw, bytes));
}
enum { VR_ROUTE_2D, VR_ROUTE_QSSR, VR_ROUTE_PSSR };
static inline int vr_renderer(int model, int has_qssr)
{
    if (model == VR_MODEL_PRO)
        return VR_ROUTE_PSSR;
    return model == VR_MODEL_BASE && has_qssr ? VR_ROUTE_QSSR : VR_ROUTE_2D;
}
static inline int vr_qssr_rate(int requested)
{
    /* Legacy STOCK/60 FPS were 30 fps TAA. Preserve the rate, require QSSR. */
    return requested == VR_QSSR_40 ? VR_QSSR_40 : VR_QSSR_60;
}
static inline int vr_profile_select(int use_qssr, int vr, int requested)
{
    return use_qssr && vr ? vr_qssr_rate(requested) : VR_STOCK;
}
static inline int vr_pro_scale(int saved)
{
    if (saved == 50) return 52;
    return saved == 35 || saved == 40 || saved == 45 || saved == 52 || saved == 60 ? saved : 45;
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
/* Reject stale or mismatched launch records before starting either VR renderer. */
static inline int vr_profile_matches_model(int model, int profile)
{
    return (model == VR_MODEL_PRO && profile == VR_STOCK) ||
           (model == VR_MODEL_BASE && vr_profile_qssr(profile));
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
    if (target == 2160 && (render == 0 || render == 720))
    {
        const vr_scene_size uhd = {1280, 720, 3840, 2160};
        return uhd;
    }
    if (render != 720 && render != 900 && render != 1116)
        render = profile == VR_QSSR_40 ? 720 : target == 1080 ? 900 : 1116;
    if (render == 1116)
        return baseline;
    const vr_scene_size scene = {render * 16u / 9u, render,
                                 target == 1080 ? 1920u : 2560u, target == 1080 ? 1080u : 1440u};
    return scene;
}
static inline int vr_qssr_2x(int profile, vr_scene_size scene)
{
    return vr_profile_qssr(profile) && scene.iw == 1280 && scene.ih == 720 &&
           scene.ow == 2560 && scene.oh == 1440;
}
static inline int vr_qssr_4k(vr_scene_size scene)
{
    return scene.iw == 1280 && scene.ih == 720 && scene.ow == 3840 && scene.oh == 2160;
}
/* The same ID drives the loader and the current-process patch check. */
static inline const char *vr_qssr_scene_id(vr_scene_size s)
{
    if (vr_qssr_4k(s)) return VR_720_X3_ID;
    if (s.ow != 2560 || s.oh != 1440) return 0;
    if (s.iw == 1280 && s.ih == 720) return VR_720_X2_ID;
    if (s.iw == 1600 && s.ih == 900) return VR_900_ID;
    if (s.iw == 1984 && s.ih == 1116) return VR_1116_ID;
    return 0;
}
static inline int vr_qssr_picture(int profile, vr_scene_size s)
{
    return vr_profile_qssr(profile) && vr_qssr_scene_id(s) != 0;
}
/* Compact contexts use QSSR Bridge's kind 4 extension. Round only the
 * working extent to full 8x8 groups. Dispatch still sees the real input. */
static inline int vr_qssr_work(vr_scene_size s, int mode, unsigned *w, unsigned *h)
{
    *w = s.ow;
    *h = s.oh;
    if (!vr_qssr_scene_id(s) || (mode != VR_WORK_1080 && mode != VR_WORK_INPUT))
        return 0;
    *w = (s.iw + 7u) & ~7u;
    *h = (s.ih + 7u) & ~7u;
    if (mode == VR_WORK_1080 && *h < 1080) {
        *w = 1920;
        *h = 1080;
    }
    return 1;
}
static inline int vr_qssr_compact_ok(unsigned long long bytes, unsigned long long alignment,
                                     unsigned long long blocks, unsigned long long full)
{
    return bytes && bytes < full && !(bytes & 65535u) && alignment == 65536 && blocks == 1;
}
static inline int vr_qssr_context_ok(vr_scene_size scene, unsigned long long bytes, unsigned long long alignment)
{
    if (!bytes || !alignment || (alignment & (alignment - 1)))
        return 0;
    if (scene.oh == 2160)
        return vr_qssr_4k(scene) && bytes == VR_QSSR_4K_BYTES && alignment == 65536;
    return (scene.oh == 1080 || scene.oh == 1440) && bytes <= (96u << 20);
}
static inline int vr_qssr_reserve_heap(int profile, vr_scene_size scene)
{
    return vr_profile_qssr(profile) && (vr_qssr_4k(scene) || (profile == VR_QSSR_40 && scene.oh == 1440));
}
static inline int vr_gen_for(int profile, int requested)
{
    if (!vr_profile_qssr(profile))
        return VR_GEN_BLEND;
    return requested == VR_GEN_OFF || requested == VR_GEN_WARP ? requested : VR_GEN_BLEND;
}
static inline int vr_fg_path(int profile, vr_scene_size scene, int requested, int verified)
{
    if (!verified || !vr_qssr_picture(profile, scene))
        return VR_FG_4K;
    return requested == VR_FG_DIRECT || requested == VR_FG_1440 ? requested : VR_FG_4K;
}
static inline int vr_fg_block(int path, int stereo, int classic, unsigned w, unsigned h, vr_scene_size scene)
{
    return stereo && classic && vr_qssr_scene_id(scene) && w == scene.iw && h == scene.ih ? path : VR_FG_4K;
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
