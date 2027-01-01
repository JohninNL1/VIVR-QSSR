/* patches.inc (included by ps5fg.c) - the game patches of patches/PPSA38500.xml, applied by this payload at launch, so
 * the PS Patch System is not needed for them. Each one is switched on by /data/vivr/ps5-fg-patch-<id> (the in-game menu's
 * "Game patches" page writes them; they apply at the next launch):
 *   fps-unlock | fps-40 | fps-full (one of the three), noblur, pssr-off, fpscounter, gpumem (base PS5), lod-75 | lod-50
 *   (one of the two), res-1368 | res-1344 | res-1296 | res-1116 | res-1080 | res-720 (one at a time; none = the game's 1440p - a
 *   flat launch's, a VR launch has its own: gp_vr_res), rt-sun (a PS5 Pro, without pro-mode; a VR launch has its own:
 *   gp_vr_pro); the VR set (GP_VR_SET: first person, the clear-picture, prone and GPU headroom patches) on by themselves
 *   at a VR launch only, unless /data/vivr/ps5-fg-patch-<id>-off (a PS5 Pro leaves vol-low out, and the GPU headroom
 *   ones under the Pro graphics tier, unless /data/vivr/ps5-fg-patch-<id>-on: gp_vr_pro_out); closefix and script-tick (Fly like Superman's script tick) are on
 *   unless /data/vivr/ps5-fg-patch-<id>-off (no menu rows).
 * Then the players' own XML patches (user_patches.inc), in the same stop.
 * m2inj calls one_patch_game (M2INJ_PATCH) once for a new game process, before anything else - before the game check,
 * which then sees "PSSR off" as the 13.00 backport has it (as native/patch/pssroff.elf does).
 * Safety: a patch is written only when every one of its sites holds the original bytes (game_patches.h, checked against
 * the eboot by make_xml.py). A patch already in place (the PS Patch System loaded too) is left as it is; anything else
 * (another game build, another patch on the same bytes) is skipped and logged. The writes happen with the game stopped
 * and are read back. */
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include "../vivr_dir.h"

#include "game_patches.h"
#include "game_patches_003.h"
/* this game's table (vi_addr.h): the same ids at the same indices in both */
#define GP_TAB (VI_IS_003 ? GP_PATCHES_003 : GP_PATCHES)
#include "../m3b3/qssr_profile.h"

#define GP_BASE 0x400000u /* the XML's addresses are the eboot's at its usual base */
#define GP_STEP_SITE VI_A(0x0afab4a0u, 0x0af01fe0u) /* the game's 1/30 s frame step (data): every frame-rate patch rewrites it */

/* A base PS5 cannot start the game with frame generation unless "GPU memory -1 GiB" is on: the game's one 6236 MiB GPU
 * block no longer fits after our display buffers (a tester's 11.20 log: 6126 MiB left, rc 0x80020023, crash). So on a
 * base PS5 that patch is applied even when its switch is off. Base and Pro differ in direct memory: 12438 MiB on base
 * consoles, 13654 MiB on a Pro (the game's own sceKernelGetDirectMemorySize in the logs). The line sits between the
 * two; a reading below 8 GiB is not trusted (it would mean this process sees another budget) and changes nothing. */
int64_t sceKernelGetDirectMemorySize(void); /* libkernel (ps5platform/kernel.h) */
enum { GP_MODEL_UNKNOWN = VR_MODEL_UNKNOWN, GP_MODEL_BASE = VR_MODEL_BASE, GP_MODEL_PRO = VR_MODEL_PRO };
static int gp_model(int64_t *mib) {
    const int64_t dms = sceKernelGetDirectMemorySize();
    *mib = dms >> 20;
    return vr_model(dms);
}
/* the base PS5's memory recipe at run time (part_m2inj.c): never 13.60's native (Pro) recipe. Releases are one build for
 * both consoles; up to v0.2.2 only a SF_POOL_BYTES=0 build was a base PS5's */
int one_base_ps5(void);
int one_base_ps5(void) {
    int64_t mib = 0;
    return gp_model(&mib) == GP_MODEL_BASE;
}
/* why the module loader leaves the flip hook's late device-memory pool out (part_m3b3c.c), NULL = it makes it: on a
 * base PS5 (no room for it next to the game, docs/base-ps5-11.40) and at a VR launch (the VR thread's eye images and
 * the headset's buffers need what it would take). Up to v0.2.3 the pool went in at VR launches on every recipe but
 * 13.60's native one, and the game died after module start-up step 7 (issues #3, #5) */
const char *one_no_pool(void);
const char *one_no_pool(void) {
    if (one_base_ps5())
        return "a base PS5";
    if (g_gp_vr)
        return "a VR launch: the headset needs that memory";
    return 0;
}

/* PSSR ON (/data/vivr/ps5-fg-keep-pssr - experimental, no menu item in v0.5: not yet confirmed on a copy that keeps PSSR;
 * the owner's 13.00 backport took it out, see below): the game keeps its PSSR upscaler and frame generation reads
 * the motion vectors from PSSR's apply instead of the fallback's (#73 / #36: the same inputs, 1440p colour, depth and
 * vectors). Three things follow at launch:
 *  - no automatic "PSSR off" (a switched-on /data/vivr/ps5-fg-patch-pssr-off is overruled too, and said so);
 *  - a copy whose PSSR check is already off (the PS Patch System's "PSSR off") gets the check's first 3 bytes back -
 *    only when its other 13 bytes are the original stub's and the import slot it jumps through is filled (a system
 *    library, or the stub's own lazy-binding path). The owner's 13.00 backport goes further: its import slot is fixed
 *    to eboot+0x12d1, "xor eax,eax; ret" (2026-12-01, the Desktop eboot.elf and the console agree) - PSSR's system
 *    call is taken out, so nothing here can bring PSSR back on that copy, and it is said so;
 *  - on a Pro, when PSSR will really be live, "GPU memory -1 GiB" goes on by itself: PSSR's ~1 GiB sits below the
 *    game's GPU block, and with it live a stock 13.00 Pro had 24 MiB left after that block - our module region and
 *    1 GiB pool did not fit (black screen). -1 GiB gives that room back (#36 ran PSSR with the block at 4700 MiB,
 *    1536 MiB smaller, for 320 s).
 * A base PS5 has no PSSR: the switch changes nothing there. */
#define GP_PSSR_STUB VI_A(0x8f67550u, 0x8ec7540u)
/* jmp [GOT]; push index; jmp PLT0. 01.003.001's whole stub hashes to the region the MVFG port took from its eboot
 * (fingerprint_003.h) */
static const uint8_t GP_PSSR_ORIGS[2][16] = {
    {0xff, 0x25, 0x0a, 0x33, 0x48, 0x01, 0x68, 0x06, 0x01, 0x00, 0x00, 0xe9, 0x80, 0xef, 0xff, 0xff},
    {0xff, 0x25, 0x12, 0xf4, 0x47, 0x01, 0x68, 0x07, 0x01, 0x00, 0x00, 0xe9, 0x70, 0xef, 0xff, 0xff},
};
#define GP_PSSR_ORIG (GP_PSSR_ORIGS[VI_IS_003 ? 1 : 0])
static const uint8_t GP_PSSR_OFF[3] = {0x31, 0xc0, 0xc3};                               /* xor eax,eax; ret */
static int gp_keep_pssr(void) {
    struct stat st;
    return stat(VIVR_DIR "ps5-fg-keep-pssr", &st) == 0;
}
/* read-only, before anything is written: can PSSR be live at this launch? (say: log the finding) */
enum { GP_PSSR_UNREADABLE = -2, GP_PSSR_NO = -1, GP_PSSR_LIVE = 0, GP_PSSR_RESTORE = 1 };
static int gp_pssr_plan(pid_t pid, uintptr_t base, int say) {
    uint8_t cur[16];
    if (rd(pid, base + GP_PSSR_STUB, cur, sizeof(cur)) != 0)
        return GP_PSSR_UNREADABLE;
    if (memcmp(cur, GP_PSSR_ORIG, sizeof(cur)) == 0) {
        if (say)
            out("PSSR: the game's own check is in place - PSSR stays on\n");
        return GP_PSSR_LIVE;
    }
    if (memcmp(cur, GP_PSSR_OFF, 3) != 0 || memcmp(cur + 3, GP_PSSR_ORIG + 3, sizeof(cur) - 3) != 0) {
        if (say)
            out("PSSR: the check at %#x holds %02x %02x %02x %02x ... (not the game's, not \"PSSR off\") - left as it "
                "is; no PSSR available on this launch\n", GP_PSSR_STUB,
                cur[0], cur[1], cur[2], cur[3]);
        return GP_PSSR_NO;
    }
    int32_t d;
    memcpy(&d, GP_PSSR_ORIG + 2, 4);
    const uintptr_t stub = base + GP_PSSR_STUB, got = stub + 6 + (intptr_t)d;
    uint64_t tgt = 0;
    const int linked = rd(pid, got, &tgt, 8) == 0 && tgt;
    const int in_eboot = tgt >= base && tgt < base + VA_EBOOT_END;
    if (!linked || (in_eboot && tgt != stub + 6)) {
        uint8_t fn[3] = {0};
        const int no = linked && rd(pid, (uintptr_t)tgt, fn, sizeof(fn)) == 0 && memcmp(fn, GP_PSSR_OFF, 3) == 0;
        if (say)
            out("PSSR: this copy took PSSR out - the check's import slot %#lx %s%s: PSSR cannot be switched on in this "
                "copy; no PSSR available on this launch\n",
                (unsigned long)got, !linked ? "is empty" : no ? "points at a function that always answers \"no PSSR\""
                                                              : "points at code of its own",
                !linked ? "" : no ? " (a backport's)" : "");
        return GP_PSSR_NO;
    }
    if (say)
        out("PSSR: this copy has the check switched off; its import -> %#lx (%s) - putting the check back\n",
            (unsigned long)tgt, in_eboot ? "bound at its first call" : "a system library");
    return GP_PSSR_RESTORE;
}
/* with the game stopped, after gp_pssr_plan said GP_PSSR_RESTORE */
static void gp_pssr_restore(pid_t pid, uintptr_t base) {
    uint8_t cur[16];
    if (wr(pid, base + GP_PSSR_STUB, GP_PSSR_ORIG, 3) != 0 || rd(pid, base + GP_PSSR_STUB, cur, sizeof(cur)) != 0 ||
        memcmp(cur, GP_PSSR_ORIG, sizeof(cur)) != 0) {
        out("PSSR: could not put the check back at %#x\n", GP_PSSR_STUB);
        return;
    }
    out("PSSR: switched back on - the check at %#x is the game's again\n", GP_PSSR_STUB);
}

static int gp_on(const char *id) {
    char p[64];
    snprintf(p, sizeof(p), VIVR_DIR "ps5-fg-patch-%s", id);
    struct stat st;
    return stat(p, &st) == 0;
}
static int gp_is_fps(const char *id) {
    return strncmp(id, "fps-", 4) == 0 && strcmp(id, "fpscounter") != 0;
}
/* the built-in patches in the game at this launch (applied or already in place): their lines in the code padding are
 * taken for frame generation's own code (cave.inc) - the first-person ones have code there, with zeros in it */
static int g_gp_in[GP_COUNT];
static int gp_written_ranges(uint32_t lo, uint32_t hi, uint32_t *va, uint32_t *len, int cap) {
    int m = 0;
    for (int i = 0; i < GP_COUNT; i++)
        for (uint32_t l = 0; g_gp_in[i] && l < GP_TAB[i].nlines && m < cap; l++) {
            const uint32_t a = GP_TAB[i].lines[l].addr - GP_BASE, n = GP_TAB[i].lines[l].len;
            if (a < hi && a + n > lo) /* only the padding's: the rest would fill cave.inc's list first (vivr PR #8) */
                va[m] = a, len[m] = n, m++;
        }
    return m;
}
/* a built-in patch in the game at this launch with a line inside [lo, hi) (VA): its name, NULL when none (cave.inc
 * names what uses the code padding) */
static const char *gp_written_at(uint32_t lo, uint32_t hi) {
    for (int i = 0; i < GP_COUNT; i++)
        for (uint32_t l = 0; g_gp_in[i] && l < GP_TAB[i].nlines; l++) {
            const uint32_t va = GP_TAB[i].lines[l].addr - GP_BASE;
            if (va < hi && va + GP_TAB[i].lines[l].len > lo)
                return GP_TAB[i].name;
        }
    return NULL;
}
/* the built-in patches in the game at this launch, an id a line, for the module (m3b3/vr.inc vr_fp_tick: the "First
 * person" toggle is there). The module cannot check the code itself: a game's code pages are execute-only, and its
 * read of the toggle's hook bytes crashed the game the moment it ran (console 2026-12-10) */
#define GP_STATE_FILE VIVR_DIR "ps5-fg-game-patches.txt"
static void gp_write_state(int pid) {
    FILE *f = fopen(GP_STATE_FILE, "w");
    if (!f) {
        out("game patches: could not write %s\n", GP_STATE_FILE);
        return;
    }
    fprintf(f, "# pid %d\n# the built-in patches in the game at this launch (written by the payload)\n", pid);
    for (int i = 0; i < GP_COUNT; i++)
        if (g_gp_in[i])
            fprintf(f, "%s\n", GP_TAB[i].id);
    fclose(f);
}

/* the players' presets for the in-game menu (m3b3/menu.inc): the module cannot list a folder, so the .txt files of
 * /data/vivr/ps5-fg-presets/ (the first 10 by name) go to /data/vivr/ps5-fg-preset-list.txt here, a name a line, at launch */
#define GP_PRESET_DIR VIVR_DIR "ps5-fg-presets"
#define GP_PRESET_LIST VIVR_DIR "ps5-fg-preset-list.txt"
#define GP_PRESET_MAX 10
static int gp_name_cmp(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}
static void gp_list_presets(void) {
    char names[24][48];
    int n = 0;
    DIR *d = opendir(GP_PRESET_DIR);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL && n < 24) {
            const size_t len = strlen(de->d_name);
            if (len < 5 || len >= sizeof(names[0]) || strcasecmp(de->d_name + len - 4, ".txt") != 0 ||
                de->d_name[0] == '.')
                continue;
            memcpy(names[n++], de->d_name, len + 1);
        }
        closedir(d);
    }
    qsort(names, (size_t)n, sizeof(names[0]), gp_name_cmp);
    FILE *f = fopen(GP_PRESET_LIST, "w");
    if (!f) {
        out("presets: could not write %s\n", GP_PRESET_LIST);
        return;
    }
    fprintf(f, "# the presets in %s, for the in-game menu (written at launch)\n", GP_PRESET_DIR);
    for (int i = 0; i < n && i < GP_PRESET_MAX; i++)
        fprintf(f, "%s\n", names[i]);
    fclose(f);
    if (n)
        out("presets: %d in %s for the menu%s\n", n < GP_PRESET_MAX ? n : GP_PRESET_MAX, GP_PRESET_DIR,
            n > GP_PRESET_MAX ? " (the first 10 by name)" : "");
}

#include "user_patches.inc" /* the players' own XML patches */

/* THE VR SET (owner 2026-12-11: VR-recommended patches that never clobber anyone's own choices, and a game started
 * without the headset that plays as it always did). At a VR launch (gp_vr_launch: /data/vivr/ps5-fg-vr there AND the PS VR2
 * connected) each is on by itself, unless /data/vivr/ps5-fg-patch-<id>-off (the menu's VR patches page); its own switch
 * (/data/vivr/ps5-fg-patch-<id>) still puts it in at every launch. One the PS Patch System has an entry switched on over (any
 * line of it) is left to that entry: the player's choice, written after us. A PS5 Pro leaves some out by default
 * (gp_vr_pro_out). */
static const char *const GP_VR_SET[] = {"fp-toggle",   "fp-fov-vr",     "vignette-off",  "darkedges-off", "dof-off",
                                        "noblur-full", "blink-off",     "exposure-fast", "stealth-expo-off", "prone",
                                        "vol-low",     "rtshadows-off", "bvh-low",       "shadows-1280",  "reflections-half"};
static int gp_in_vr_set(const char *id) {
    for (size_t k = 0; k < sizeof(GP_VR_SET) / sizeof(GP_VR_SET[0]); k++)
        if (strcmp(GP_VR_SET[k], id) == 0)
            return 1;
    return 0;
}
#define GP_VR_PRO_TIER_FLAG VIVR_DIR "ps5-fg-vr-pro-tier"
/* the VR set's patches a PS5 Pro leaves out of a VR launch unless /data/vivr/ps5-fg-patch-<id>-on (the menu's ON):
 * vol-low always (Volumetrics AUTO = NORMAL), and the GPU headroom ones under the Pro graphics tier (QUALITY, the
 * game's own Pro preset). With the PS5 preset (PERFORMANCE, BALANCED) they go in, as on a base PS5 (owner 2026-12-06:
 * a fresh install's picture looked softer and more aliased in the distance than his, which had them ON; over four
 * launches they had made no measurable difference to the head-turn hitches, docs/vr-tests.md). A base PS5, or a
 * console not known, keeps them all in */
static int gp_vr_pro_out(const char *id, int model) {
    static const char *const HEADROOM[] = {"rtshadows-off", "bvh-low", "shadows-1280", "reflections-half"};
    if (model != GP_MODEL_PRO)
        return 0;
    if (strcmp(id, "vol-low") == 0)
        return 1;
    struct stat st;
    if (stat(GP_VR_PRO_TIER_FLAG, &st) != 0)
        return 0;
    for (size_t k = 0; k < sizeof(HEADROOM) / sizeof(HEADROOM[0]); k++)
        if (strcmp(HEADROOM[k], id) == 0)
            return 1;
    return 0;
}
/* the PS VR2 connected: its USB device, 054c:0cde (read on the console 2026-12-11 through each /dev/ugenB.A's device
 * descriptor - FreeBSD's USB_GET_DEVICE_DESC; a payload may open them), its node into where */
#define GP_USB_GET_DEVICE_DESC 0x40125569ul /* _IOR('U', 105, usb_device_descriptor: 18 bytes) */
static int gp_psvr2(char *where, size_t cap) {
    for (int b = 0; b < 4; b++)
        for (int a = 2; a < 10; a++) { /* .1: the root hubs */
            char path[24];
            snprintf(path, sizeof(path), "/dev/ugen%d.%d", b, a);
            const int fd = open(path, O_RDONLY);
            if (fd < 0)
                continue;
            uint8_t dd[18] = {0};
            const int ok = ioctl(fd, GP_USB_GET_DEVICE_DESC, dd) == 0;
            close(fd);
            if (ok && (dd[8] | dd[9] << 8) == 0x054c && (dd[10] | dd[11] << 8) == 0x0cde) {
                snprintf(where, cap, "%s", path);
                return 1;
            }
        }
    return 0;
}
/* VR: libSceHmd2 starts only for a PS VR2 app - attribute3 bit 0x400 in the game's app info, else sceHmd2Initialize
 * returns 0x8a72001f. The bit comes from the system's app database at launch (vr-enable.elf, VR-DESIGN.md); setting it
 * in the running game's record does not work (the sysctl returns 0 and the record stays as it was, console 2026-12-06).
 * The record: sysctl {CTL_KERN, KERN_PROC, 0x23, pid}, attribute3 at +0x4c of 0x58 bytes. 1 = a PS VR2 app, 0 = not,
 * -1 = not readable (then as before: VR is tried) */
static int gp_vr_app(int pid) {
    int mib[4] = {CTL_KERN, KERN_PROC, 0x23, pid};
    uint8_t ai[0x58] = {0};
    size_t len = sizeof(ai);
    if (sysctl(mib, 4, ai, &len, NULL, 0) != 0) {
        out("VR: the game's app info could not be read (errno %d)\n", errno);
        return -1;
    }
    uint32_t a3 = 0;
    memcpy(&a3, ai + 0x4c, 4);
    out("VR: the game is %sa PS VR2 app (attribute3 %#x)\n", a3 & 0x400u ? "" : "NOT ", a3);
    return (a3 & 0x400u) != 0;
}
/* this launch's kind, decided once a game process: 1 = VR, 0 = flat. VR is on by default (owner 2026-12-06: a first
 * launch with the headset goes straight into VR, the disclaimer in the headset); the menu's VR headset OFF writes
 * /data/vivr/ps5-fg-vr-off. VR = that switch absent, the PS VR2 connected and the game marked as a PS VR2 app: unmarked
 * (vr-enable.elf never sent), Hmd2 would refuse the game after the VR patches went in - a first-person game on the TV -
 * so it is a flat launch with a notification, and vr_hmd_note tells the module there is no headset. Logged, and written
 * for the menu (its VR patches page says which, and why) */
#define GP_VR_LAUNCH_FILE VIVR_DIR "ps5-fg-vr-launch.txt"
static unsigned gp_qssr_number(const char *path, unsigned fallback) {
    FILE *f = fopen(path, "r");
    if (!f)
        return fallback;
    unsigned n;
    char extra;
    int count = fscanf(f, "%u %c", &n, &extra);
    fclose(f);
    return count == 1 ? n : fallback;
}
static int g_gp_profile;
static vr_scene_size g_gp_scene;
static int g_gp_force_tv120;
/* An external owner of even one setter must not be mixed with our cap.
 * The longer variant covers all five common sites plus both TV locks. */
static int gp_external_fps(void) {
    char conflict[128];
    for (int i = 0; i < GP_COUNT; i++) {
        const struct gp_patch *patch = &GP_TAB[i];
        if (strcmp(patch->id, VR_40_TV_ID) != 0)
            continue;
        for (uint32_t j = 0; j < patch->nlines; j++) {
            const struct gp_line *line = &patch->lines[j];
            const uint32_t va = line->addr - GP_BASE;
            if (up_wants_site(line->addr, line->len) ||
                up_psp_touches(va, va + line->len, conflict, sizeof(conflict)))
                return 1;
        }
        return 0;
    }
    return 1;
}
static int g_gp_vr_app = -1; /* gp_vr_app of this launch's game (vr_hmd_note) */
/* Stock 01.002.001 dump, 2026-12-30. FP_REGIONS covers the first 0x800
 * bytes of apply. Native reconstruction depends on the later UAV bindings,
 * conditional third dispatch, and context writer too. Read only on opt-in.
 * 01.003.001: the same three from its decrypted eboot, 2027-01-01
 * (patches/make_xml_003.py --eboot prints them). */
static int gp_taa_matches(int pid, uintptr_t base) {
    static const struct gp_site { uint32_t va, len; uint64_t hash; } both[2][3] = {
        {{0x62eae60, 0x2030, UINT64_C(0x5f43e2e8f487d174)},
         {0x920b80, 0x119, UINT64_C(0x0a4f6983e21f053f)},
         {0x62eabb0, 0x1b0, UINT64_C(0x5911e67a1eab0548)}},
        {{0x61f9980, 0x2030, UINT64_C(0xf3d2a582a3acba11)},
         {0x931b60, 0x119, UINT64_C(0x909892173341f392)},
         {0x61f96d0, 0x1b0, UINT64_C(0x0b04da101d434839)}},
    };
    const struct gp_site *const sites = both[VI_IS_003 ? 1 : 0];
    uint8_t bytes[1024];
    for (size_t i = 0; i < 3; ++i) {
        uint64_t hash = UINT64_C(0xcbf29ce484222325);
        for (size_t pos = 0; pos < sites[i].len; ) {
            size_t n = sites[i].len - pos;
            if (n > sizeof(bytes))
                n = sizeof(bytes);
            if (rd(pid, base + sites[i].va + pos, bytes, n) != 0)
                return 0;
            for (size_t j = 0; j < n; ++j)
                hash = (hash ^ bytes[j]) * UINT64_C(0x100000001b3);
            pos += n;
        }
        if (hash != sites[i].hash)
            return 0;
    }
    return 1;
}
static int gp_vr_launch(int pid, uintptr_t base, int model, int use_qssr) {
    static int for_pid = -1, kind = 0;
    if (pid == for_pid)
        return kind;
    for_pid = pid;
    struct stat st;
    const int on = stat(VIVR_DIR "ps5-fg-vr-off", &st) != 0;
    char where[24] = "";
    const int hmd = on && gp_psvr2(where, sizeof(where));
    g_gp_vr_app = on ? gp_vr_app(pid) : -1; /* also for a headset plugged in mid-game (vr_hmd_note) */
    kind = hmd && g_gp_vr_app != 0;
    const char *why = kind  ? "the PS VR2 is connected and VR is on"
                      : hmd ? "the game is not marked as a PS VR2 app (send vr-enable.elf once)"
                      : on  ? "VR is on, but no PS VR2 is connected"
                            : "VR is off (" VIVR_DIR "ps5-fg-vr-off)";
    out("launch: %s - %s%s%s%s: %s\n", kind ? "VR" : "flat", why, kind ? " (" : "", kind ? where : "",
        kind ? ")" : "", kind ? "the VR patches go in by themselves" : "no VR patches");
    if (hmd && !kind)
        notify("VIVR: no VR this time - the game is not marked as a PS VR2 app.\n"
               "Close it, send vr-enable.elf once, then start it again.");
    const unsigned fw = kernel_get_fw_version();
    const int eligible = !ONE_DIAG && vr_profile_supported(fw, sceKernelGetDirectMemorySize());
    int requested = VR_PROFILE_DEFAULT;
    FILE *setting = use_qssr && kind ? fopen(VR_PROFILE_FLAG, "r") : NULL;
    if (setting) {
        requested = VR_STOCK; /* malformed selection must not request the 40 fps patch */
        char value[16];
        if (fgets(value, sizeof(value), setting) && (value[1] == 0 || value[1] == '\n' || value[1] == '\r'))
            requested = value[0] - '0';
        fclose(setting);
    }
    if (kind && !eligible) {
        g_vi_skip = "VIVR: unsupported VR launch. Starting VI in 2D.";
        return -1;
    }
    g_gp_profile = vr_profile_select(use_qssr, kind, requested);
    if (kind && !vr_profile_matches_model(model, g_gp_profile)) {
        g_vi_skip = "VIVR: VR profile does not match this console. Starting VI in 2D.";
        return -1;
    }
    if (g_gp_profile && gp_external_fps()) {
        g_vi_skip = "VIVR: external FPS patch conflicts with QSSR. Starting VI in 2D.";
        return -1;
    }
    if (g_gp_profile && !gp_taa_matches(pid, base)) {
        g_vi_skip = "VIVR: QSSR renderer does not match. Starting VI in 2D.";
        return -1;
    }
    out("VIVR: %s, %s\n", model == GP_MODEL_PRO ? "PS5 Pro" : "base PS5 / Slim",
        kind ? (g_gp_profile ? "QSSR" : "PSSR") : "2D");
    unsigned render = 0, target = 1440, gen = VR_GEN_DEFAULT;
    if (vr_profile_qssr(g_gp_profile)) {
        render = gp_qssr_number(VR_RENDER_FLAG, 0);
        target = gp_qssr_number(VR_TARGET_FLAG, 1440);
        gen = vr_gen_for(g_gp_profile, gp_qssr_number(VR_GEN_FLAG, VR_GEN_DEFAULT));
    }
    g_gp_scene = vr_scene_for(g_gp_profile, render, target);
    g_gp_force_tv120 = g_gp_profile == VR_QSSR_40 && up_psp_forces_120hz();
    FILE *f = fopen(GP_VR_LAUNCH_FILE, "w");
    int saved = 0;
    if (f) {
        saved = fprintf(f, "%s\n%s\nprofile %d %u %d %u %u %u\n", kind ? "vr" : "flat", why, pid,
                        eligible ? fw : 0u, g_gp_profile, g_gp_scene.ih, g_gp_scene.oh, gen) > 0;
        if (fclose(f) != 0)
            saved = 0;
    }
    if (kind && !saved) {
        g_vi_skip = "VIVR: could not save the VR launch profile. Starting VI in 2D.";
        return -1;
    }
    if (g_gp_profile) {
        unsigned fps = vr_profile_fps(g_gp_profile);
        out("VR: game %u fps, %u stereo pairs/s, %s, %up to %up, %s\n",
            fps, gen ? 60u : fps, "QSSR requested",
            g_gp_scene.ih, g_gp_scene.oh,
            gen == VR_GEN_OFF ? "generation off" : gen == VR_GEN_WARP ? "single-source warp" : "motion blend");
    }
    return kind;
}
/* a PS Patch System entry switched on over any line of built-in patch i: its name into name */
static int gp_psp_over(int i, char *name, size_t cap) {
    for (uint32_t l = 0; l < GP_TAB[i].nlines; l++) {
        const uint32_t va = GP_TAB[i].lines[l].addr - GP_BASE;
        if (up_psp_touches(va, va + GP_TAB[i].lines[l].len, name, cap))
            return 1;
    }
    return 0;
}
/* Original VIVR Pro scale and preset settings do not override the
 * independently saved QSSR input and target. */
#define GP_VR_RES_FLAG VIVR_DIR "ps5-fg-vr-res"
static int gp_vr_res(int model, char *id, size_t cap, int say) {
    int p = 0;
    if (model == GP_MODEL_BASE && vr_profile_qssr(g_gp_profile)) {
        const char *scene_id = vr_qssr_scene_id(g_gp_scene);
        if (scene_id)
            snprintf(id, cap, "%s", scene_id);
        else if (g_gp_scene.ih == 900 && g_gp_scene.oh == 1080)
            snprintf(id, cap, "%s", VR_900_HD_ID);
        else
            snprintf(id, cap, "res-qssr-%u", g_gp_scene.ih);
        return 0; /* keep the saved resolution intact for STOCK */
    }
    if (model != GP_MODEL_PRO) {
        id[0] = 0;
        return 0;
    }
    p = vr_pro_scale((int)gp_qssr_number(GP_VR_RES_FLAG, 45));
    snprintf(id, cap, "pssr-%d", p);
    if (say)
        out("game patches: VR launch: PSSR %d %% (%dx%d, upscaled to 4K)\n", p,
            p == 52 ? 1984 : 3840 * p / 100, p == 52 ? 1116 : 2160 * p / 100);
    return 1;
}

/* THE VR GRAPHICS PAGE'S PRO SETTINGS (a PS5 Pro, a VR launch with PSSR live; native/m3b3/menu.inc MVR_NUM / MVR_ON):
 *   /data/vivr/ps5-fg-vr-pro-tier   present = the Pro graphics tier: the game's own Pro preset (GI, ray-traced local
 *                                   shadows, BVH 3, ray-traced sun at tier 2, ...), no PS5 preset;
 *   /data/vivr/ps5-fg-vr-rt-sun     "1" = ray-traced sun shadows at tier 1 (rt-sun), "2" = the Pro's tier 2 (rt-sun-pro
 *                                   on the PS5 preset); none = off (rt-sun-off under the Pro tier);
 *   /data/vivr/ps5-fg-vr-bvh        the BVH quality: "2" (bvh-base under the Pro tier; the PS5 preset's own), "3"
 *                                   (bvh-pro on the PS5 preset; the Pro tier's own); none = 0, LOW (bvh-low, the
 *                                   presets BALANCED and PERFORMANCE: owner 2026-12-06).
 * No source sets the Pro's fields apart (one tier read picks all nine: patches/make_xml.py), so each row patches its
 * readers. The menu's QUALITY (all three at the Pro's) is the game's own Pro preset, nothing patched; BALANCED and
 * PERFORMANCE (none) the PS5 preset alone */
#define GP_VR_RT_SUN_FLAG VIVR_DIR "ps5-fg-vr-rt-sun"
#define GP_VR_BVH_FLAG VIVR_DIR "ps5-fg-vr-bvh"
struct gp_vr_pro {
    int tier, sun, bvh;
};
static struct gp_vr_pro gp_vr_pro_read(void) {
    struct gp_vr_pro p = {0, 0, 0};
    struct stat st;
    p.tier = stat(GP_VR_PRO_TIER_FLAG, &st) == 0;
    FILE *b = fopen(GP_VR_BVH_FLAG, "r");
    if (b) {
        if (fscanf(b, "%d", &p.bvh) != 1 || (p.bvh != 2 && p.bvh != 3))
            p.bvh = 0;
        fclose(b);
    }
    FILE *f = fopen(GP_VR_RT_SUN_FLAG, "r");
    if (f) {
        if (fscanf(f, "%d", &p.sun) != 1 || p.sun < 0 || p.sun > 2)
            p.sun = 0;
        fclose(f);
    }
    return p;
}
/* whether one of the Pro settings' patches is wanted (vp: they apply at this launch) */
static int gp_vr_pro_want(const char *id, int vp, struct gp_vr_pro p) {
    if (strcmp(id, "rt-sun") == 0)
        return vp && p.sun == 1;
    if (strcmp(id, "rt-sun-pro") == 0)
        return vp && !p.tier && p.sun == 2;
    if (strcmp(id, "rt-sun-off") == 0)
        return vp && p.tier && p.sun == 0;
    if (strcmp(id, "bvh-pro") == 0)
        return vp && !p.tier && p.bvh == 3;
    if (strcmp(id, "bvh-base") == 0)
        return vp && p.tier && p.bvh == 2;
    return 0;
}
static int gp_is_vr_pro(const char *id) {
    return strcmp(id, "rt-sun-pro") == 0 || strcmp(id, "rt-sun-off") == 0 || strcmp(id, "bvh-pro") == 0 ||
           strcmp(id, "bvh-base") == 0;
}
/* a GPU headroom patch on a site the Pro settings decide (the same bytes): BVH quality always - bvh-low is the RT
 * detail row's LOW (0; the default of BALANCED and PERFORMANCE), 2 / 3 its BASE / PRO - and the sun shadow map with
 * the ray-traced sun at the Pro's tier or under the Pro tier */
static int gp_vr_pro_owns(const char *id, int vp, struct gp_vr_pro p) {
    if (!vp)
        return 0;
    if (strcmp(id, "bvh-low") == 0)
        return 1;
    if (strcmp(id, "shadows-1280") == 0)
        return p.tier || p.sun == 2;
    return 0;
}

/* 0: waiting for code or a game memory budget. 1: done. -1: unsupported, stop before changes. */
int one_patch_game(int pid);
int one_patch_game(int pid) {
    const uintptr_t base = (uintptr_t)kernel_dynlib_mapbase_addr(pid, 0);
    if (!base)
        return 0;
    // A Home reading of zero must never authorize game changes. Wait for
    // VI's own memory budget before selecting any profile or reading mods.
    const int64_t bytes = sceKernelGetDirectMemorySize();
    if (bytes == 0)
        return 0;
    const int64_t dms_mib = bytes >> 20;
    if (!vr_profile_supported(kernel_get_fw_version(), bytes)) {
        out("game check: unsupported memory budget %lld MiB or firmware\n", (long long)dms_mib);
        return -1;
    }
    const int model = vr_model(bytes);
    static int loaded_for;
    static int use_qssr;
    if (loaded_for != pid) {
        app_info_t ai = {0};
        if (sceKernelGetAppInfo(pid, &ai) != 0)
            return 0;
        g_vi_title = vi_title(&ai, sizeof(ai));
        if (!g_vi_title) {
            g_vi_skip = "VIVR: unrecognized title. Starting in 2D.";
            return -1;
        }
        const int version = vi_identify(pid, base, rd);
        if (!version)
            return 0;
        out("game detected: %s %s, direct memory %lld MiB\n", g_vi_title,
            vi_build_name((enum vi_build)version), (long long)dms_mib);
        if (!vi_has_vr_profile((enum vi_build)version)) {
            g_vi_skip = "VIVR: unrecognized VI executable. Starting in 2D.";
            return -1;
        }
        g_vi_003 = version == VI_003; /* every address from here on (vi_addr.h) */
        struct stat st;
        const int module = model == GP_MODEL_BASE && stat(VR_MODULE_FILE, &st) == 0 && S_ISREG(st.st_mode);
        const int route = vr_renderer(model, module);
        use_qssr = route == VR_ROUTE_QSSR;
        if (route == VR_ROUTE_2D) {
            g_vi_skip = "VIVR: QSSR missing. Starting VI in 2D.\nInstall " VR_MODULE_FILE;
            return -1;
        }
        up_load();
        gp_list_presets();
        loaded_for = pid;
    }
    int want[GP_COUNT], n = 0, fps = 0, res = 0;

    static int said; /* this can run more than once for one launch (0 = not readable yet): say it once */
    const int vr = gp_vr_launch(pid, base, model, use_qssr);
    if (vr < 0)
        return -1;
    char vr_on[400] = "", vr_off[200] = "", vr_pro_out[120] = "", vr_res[16] = "";
    const int vr_pssr = vr && gp_vr_res(model, vr_res, sizeof(vr_res), !said);
    const int keep = vr ? vr_pssr : model == GP_MODEL_PRO && gp_keep_pssr();
    g_gp_keep_pssr = keep && model != GP_MODEL_BASE; /* the game check's (checks.inc) */
    g_gp_qssr_headroom = vr && vr_qssr_reserve_heap(g_gp_profile, g_gp_scene);
    g_gp_vr = vr;                                    /* the game check's TileHeap and the late pool (checks.inc) */
    /* PSSR ON: whether PSSR can really be live decides "PSSR off" and the GPU memory below (read-only here) */
    int pssr = GP_PSSR_NO;
    if (keep && model != GP_MODEL_BASE) {
        if (!said && vr_pssr)
            out("PSSR: the VR resolution PSSR %s %% - keeping PSSR\n", vr_res + 5);
        else if (!said)
            out("PSSR: " VIVR_DIR "ps5-fg-keep-pssr is there - keeping PSSR (experimental)\n");
        pssr = gp_pssr_plan((pid_t)pid, base, !said);
        if (pssr == GP_PSSR_UNREADABLE)
            return 0; /* the game's code is not readable yet */
    }
    const int pssr_live = pssr == GP_PSSR_LIVE || pssr == GP_PSSR_RESTORE;
    if (vr_pssr && !pssr_live) {
        g_vi_skip = "VIVR: PSSR unavailable on this copy. Starting VI in 2D.";
        return -1;
    }
    /* the PSSR scale kept at this launch, as a percent (0 = none): a VR launch's VR resolution, else the player's
     * pssr-NN switch on a Pro with PSSR live. The texture LOD bias patch below is wanted only at the low scales */
    int pssr_pct = 0;
    if (pssr_live) {
        if (vr_pssr)
            pssr_pct = atoi(vr_res + 5); /* vr_res is "pssr-NN" */
        else
            for (int i = 0; i < GP_COUNT; i++) {
                const char *pid = GP_TAB[i].id;
                if (strncmp(pid, "pssr-", 5) == 0 && pid[5] >= '0' && pid[5] <= '9' && gp_on(pid))
                    pssr_pct = atoi(pid + 5);
            }
    }
    /* PRO MODE (/data/vivr/ps5-fg-patch-pro-mode, experimental): the stub stays the game's, so it answers "a Pro" to all
     * of its callers (quality tier, memory, ...); "pro-mode" takes PSSR alone out (make_xml.py pro_mode), and frame
     * generation still gets the fallback upscaler. A Pro only; /data/vivr/ps5-fg-keep-pssr wins over it. */
    const int pro = !vr && gp_on("pro-mode") && model == GP_MODEL_PRO && !keep;
    /* the VR graphics page's Pro settings (gp_vr_pro_read): at a VR launch with PSSR live (a PS5 Pro) */
    const unsigned mip = vr && vr_qssr_picture(g_gp_profile, g_gp_scene) &&
                         !strcmp(vr_res, vr_qssr_scene_id(g_gp_scene)) && gp_qssr_number(VR_Q_QUALITY, 1) == 1
                             ? gp_qssr_number(VR_Q_MIP, VR_MIP_BALANCED) : VR_MIP_STOCK;
    const int vp = vr && vr_pssr && pssr_live;
    struct gp_vr_pro vpro = {0, 0, 0};
    if (vp)
        vpro = gp_vr_pro_read();
    if (vp && !said)
        out("game patches: VR launch: Pro settings - graphics tier %s, ray-traced sun shadows %s, BVH quality %s\n",
            vpro.tier ? "PRO (the game's Pro preset, no PS5 preset)" : "base (the PS5 preset)",
            vpro.sun == 2 ? "PRO (tier 2)" : vpro.sun == 1 ? "LOW (tier 1)" : "off",
            vpro.bvh == 3 ? "PRO (3)" : vpro.bvh == 2 ? "base (2)" : "LOW (0)");
    for (int i = 0; i < GP_COUNT; i++) {
        const char *id = GP_TAB[i].id;
        want[i] = gp_on(id);
        if (!strcmp(id, "q-mip-balanced"))
            want[i] = mip == VR_MIP_BALANCED;
        if (!strcmp(id, "q-mip-auto"))
            want[i] = mip == VR_MIP_AUTO;
        /* These two patches belong exclusively to the 40 fps VR profile.
         * Do not change any of the user's saved flat-screen switches. */
        if (strcmp(id, VR_40_ID) == 0 || strcmp(id, VR_40_TV_ID) == 0)
            want[i] = g_gp_profile == VR_QSSR_40 && strcmp(id, g_gp_force_tv120 ? VR_40_TV_ID : VR_40_ID) == 0;
        else if (g_gp_profile && want[i] && gp_is_fps(id)) {
            if (!said)
                out("game patches: %s left out for this VR profile\n", id);
            want[i] = 0;
        }
        if (want[i] && gp_is_fps(id) && fps++) {
            out("game patches: %s also switched on - only one frame-rate patch at a time, skipped\n", id);
            want[i] = 0;
        }
        if (strcmp(id, "gpumem") == 0 && !want[i] && (model == GP_MODEL_BASE || (pssr_live && model == GP_MODEL_PRO))) {
            want[i] = 1;
            if (!said && model == GP_MODEL_BASE)
                out("game patches: base PS5 (direct memory %lld MiB): \"%s\" switched on automatically - the game cannot "
                    "start with frame generation without it\n", (long long)dms_mib, GP_TAB[i].name);
            else if (!said)
                out("game patches: PSSR will be live on this Pro: \"%s\" switched on automatically - PSSR's memory and "
                    "frame generation's do not both fit otherwise\n", GP_TAB[i].name);
        }
        /* the close game fix: on unless /data/vivr/ps5-fg-patch-closefix-off (no menu row since v0.7 - it only fixes
         * the hang / CE-108255-1 when the game is closed from the PS menu after loading a save) */
        if (strcmp(id, "closefix") == 0 && !want[i] && !gp_on("closefix-off")) {
            want[i] = 1;
            if (!said)
                out("game patches: \"%s\" on by default (" VIVR_DIR "ps5-fg-patch-closefix-off turns it off)\n",
                    GP_TAB[i].name);
        }
        /* the script tick (Fly like Superman, menu.inc fly_tick): on unless /data/vivr/ps5-fg-patch-script-tick-off - with
         * the menu's row off it changes nothing (the stub's slot stays 0 until the module writes it) */
        if (strcmp(id, "script-tick") == 0 && !want[i] && !gp_on("script-tick-off")) {
            want[i] = 1;
            if (!said)
                out("game patches: \"%s\" on by default (" VIVR_DIR "ps5-fg-patch-script-tick-off turns it off)\n",
                    GP_TAB[i].name);
        }
        /* skip intro logos: on unless /data/vivr/ps5-fg-patch-skipintro-off (owner 2026-12-07: wanted by default; its
         * menu row is on the TV's Game patches page only, so a headset-only player could not turn it on). The -off wins
         * over an older install's ps5-fg-patch-skipintro */
        if (strcmp(id, "skipintro") == 0) {
            const int off = gp_on("skipintro-off");
            if (want[i] != !off && !said)
                out("game patches: \"%s\" %s\n", GP_TAB[i].name,
                    off ? "off (" VIVR_DIR "ps5-fg-patch-skipintro-off)"
                        : "on by default (" VIVR_DIR "ps5-fg-patch-skipintro-off turns it off)");
            want[i] = !off;
        }
        /* PSSR off, always (unless /data/vivr/ps5-fg-keep-pssr): frame generation reads its motion vectors from the
         * non-PSSR upscaler by default, and with PSSR live a Pro has ~1 GiB less free after the game's GPU block (a
         * tester's 13.00 Pro with the stock code: 24 MiB left, our module's memory failed, black screen). A copy that
         * already has it (a backport, the PS Patch System) is left as it is. With pro mode, "pro-mode" does it. */
        if (strcmp(id, "pro-mode") == 0 && want[i] && !pro) {
            if (!said)
                out("game patches: \"%s\" is switched on, but %s - not applied\n", GP_TAB[i].name,
                    keep ? VIVR_DIR "ps5-fg-keep-pssr is there" : "this is not a PS5 Pro");
            want[i] = 0;
        }
        /* one draw distance at a time (the same site): 75% wins */
        if (strcmp(id, "lod-50") == 0 && want[i] && gp_on("lod-75")) {
            if (!said)
                out("game patches: \"%s\" also switched on - only one draw distance at a time, 75%% kept\n",
                    GP_TAB[i].name);
            want[i] = 0;
        }
        /* a base PS5 renders at 1080p unless a resolution is chosen: /data/vivr/ps5-fg-patch-res-1296 / -720, or -1440 for
         * the game's own 1440p (the menu writes it there). Its GPU has ~60% of a Pro's for the game and, in VR, the
         * eye images (owner 2026-12-10) */
        if (strcmp(id, "res-1080") == 0 && !want[i] && !vr && model == GP_MODEL_BASE && !gp_on("res-1296") &&
            !gp_on("res-720") && !gp_on("res-1440")) {
            want[i] = 1;
            if (!said)
                out("game patches: base PS5: \"%s\" switched on automatically (" VIVR_DIR "ps5-fg-patch-res-1440 keeps the "
                    "game's 1440p)\n", GP_TAB[i].name);
        }
        /* a VR launch: the VR render resolution (gp_vr_res) instead of the player's own, which a flat launch keeps */
        if (vr && strncmp(id, "res-", 4) == 0)
            want[i] = strcmp(id, vr_res) == 0;
        else if (strncmp(id, "res-qssr-", 9) == 0)
            want[i] = 0;
        /* PSSR's scales and the PS5 preset: PSSR's own patches, written only with PSSR live. At a VR launch the VR
         * resolution PSSR NN % puts its scale in, and the PS5 preset goes in with it unless the VR graphics page's Pro
         * graphics tier is on (gp_vr_pro_read; owner 2026-12-05: PSSR 45 % with the PS5 preset as the default; the
         * beach club at PSSR 35 % with the Pro preset had the game's frame on the GPU into our block in 97 % of frames,
         * 2-6 Hmd2 catch-ups a second, with the PS5 preset 0 % and none); flat, their switches */
        const int pssr_scale_id = strncmp(id, "pssr-", 5) == 0 && id[5] >= '0' && id[5] <= '9';
        if (pssr_scale_id || strcmp(id, "ps5-preset") == 0) {
            if (vr)
                want[i] = vr_pssr && (pssr_scale_id ? strcmp(id, vr_res) == 0 : !vpro.tier);
            if (want[i] && !pssr_live) {
                if (!said)
                    out("game patches: \"%s\" needs PSSR live, and it is not at this launch - not applied\n",
                        GP_TAB[i].name);
                want[i] = 0;
            }
        }
        /* this build's two PSSR-size patches (make_xml.py pssr_jitter / pssr_lodbias, upstream 0d8af16): on where PSSR
         * is live on a Pro - the jitter length (128 phases) at any kept scale (fewer flickering dots where bright sky
         * shows through foliage, no GPU cost), the texture LOD bias only at the low scales whose big upscale makes the
         * game's own -2.51 oversharpen the alpha-tested foliage (35 / 40 %; 45 % marginal, off; 52 / 60 % off, as
         * upstream drops it at 50). /data/vivr/ps5-fg-patch-pssr-jitter-off / -pssr-lodbias-off turn each off;
         * -pssr-lodbias-on forces the bias at 45 / 52 / 60 %. Policy-driven, not the plain switch (they only matter
         * with PSSR live) */
        if (strcmp(id, "pssr-jitter") == 0 || strcmp(id, "pssr-lodbias") == 0) {
            const int lod = strcmp(id, "pssr-lodbias") == 0;
            int w = pssr_live && !gp_on(lod ? "pssr-lodbias-off" : "pssr-jitter-off");
            if (w && lod)
                w = pssr_pct == 35 || pssr_pct == 40 || gp_on("pssr-lodbias-on");
            if (!said && pssr_live)
                out("game patches: \"%s\" %s at PSSR %d %%%s\n", GP_TAB[i].name, w ? "on" : "off", pssr_pct,
                    lod && !w && !gp_on("pssr-lodbias-off")
                        ? " (the game's own bias suits this scale; " VIVR_DIR "ps5-fg-patch-pssr-lodbias-on forces it)"
                        : "");
            want[i] = w;
        }
        /* the heat haze switch (make_xml.py heat_haze_live): in at every VR launch, where native/m3b3/vr.inc sets it from
         * the VR patches page's Heat haze row (AUTO: off from the first live PSSR switch on) */
        if (strcmp(id, "haze-live") == 0)
            want[i] = vr;
        /* one render resolution at a time (the same site): the first in the table (the highest) wins. The PS Patch
         * System's own resolution entries write the same site after us, and theirs is what the game gets */
        if (strncmp(id, "res-", 4) == 0 && want[i]) {
            if (res++) {
                if (!said)
                    out("game patches: \"%s\" also switched on - only one render resolution at a time, skipped\n",
                        GP_TAB[i].name);
                want[i] = 0;
            } else if (!said) {
                uint32_t pva[4], plen[4];
                const uint32_t site = GP_TAB[i].lines[0].addr - GP_BASE;
                if (up_psp_ranges(site, site + GP_TAB[i].lines[0].len, pva, plen, 4) > 0)
                    out("game patches: \"%s\" - but a PS Patch System entry on the same site is switched on and writes "
                        "after us: turn it off there, or its resolution is the one the game gets\n", GP_TAB[i].name);
            }
        }
        /* at a VR launch the VR graphics page's Pro settings decide the ray-traced sun (gp_vr_pro_want), not the flat
         * launch's PS5 Pro look (rt-sun's own switch); their own patches never go in flat */
        if ((vr && strcmp(id, "rt-sun") == 0) || gp_is_vr_pro(id))
            want[i] = gp_vr_pro_want(id, vp, vpro);
        /* the PS5 Pro look: a Pro's GPU time only (the club: the game ~3 ms over its frame on a Pro), and not with pro
         * mode, whose preset has its own tier (2) that this would lower */
        if (strcmp(id, "rt-sun") == 0 && want[i] && (model != GP_MODEL_PRO || pro)) {
            if (!said)
                out("game patches: \"%s\" is switched on, but %s - not applied\n", GP_TAB[i].name,
                    pro ? "pro mode is on (its preset has ray-traced sun shadows of its own)" : "this is not a PS5 Pro");
            want[i] = 0;
        }
        /* a GPU headroom patch on a site the Pro settings decide (gp_vr_pro_owns): theirs, whatever its switches -
         * bvh-low is in exactly when the RT detail row is LOW */
        const int owned = gp_vr_pro_owns(id, vp, vpro);
        if (owned) {
            const int pick = strcmp(id, "bvh-low") == 0 && vpro.bvh == 0;
            char onf[40];
            snprintf(onf, sizeof(onf), "%s-on", id);
            if (!said && !pick && (want[i] || gp_on(onf)))
                out("game patches: VR launch: \"%s\" left out - the VR graphics page's Pro settings set the same "
                    "setting\n", GP_TAB[i].name);
            want[i] = pick;
        }
        /* the VR set (GP_VR_SET): at a VR launch on by itself - unless switched off for VR, or the PS Patch System has
         * an entry of the player's on over it */
        if (gp_in_vr_set(id) && !want[i] && vr && !owned) {
            char off[40], on[40], psp[96];
            snprintf(off, sizeof(off), "%s-off", id);
            snprintf(on, sizeof(on), "%s-on", id);
            char *list = vr_off;
            size_t cap = sizeof(vr_off);
            if (gp_on(off)) {
                /* switched off for VR: listed */
            } else if (gp_vr_pro_out(id, model) && !gp_on(on)) {
                list = vr_pro_out, cap = sizeof(vr_pro_out); /* a Pro's default: listed apart */
            } else if (gp_psp_over(i, psp, sizeof(psp))) {
                if (!said)
                    out("game patches: VR launch: \"%s\" left to the PS Patch System (its \"%s\" is switched on over "
                        "it)\n", GP_TAB[i].name, psp);
                list = NULL;
            } else {
                want[i] = 1;
                list = vr_on, cap = sizeof(vr_on);
            }
            if (list && strlen(list) + strlen(id) + 3 < cap)
                snprintf(list + strlen(list), cap - strlen(list), "%s%s", list[0] ? ", " : "", id);
        }
        if (strcmp(id, "pssr-off") == 0) {
            if (keep) {
                if (want[i] && !said)
                    out("game patches: \"%s\" is switched on, but " VIVR_DIR "ps5-fg-keep-pssr is there - not applied\n",
                        GP_TAB[i].name);
                want[i] = 0;
            } else if (pro) {
                if (!said)
                    out("game patches: pro mode (" VIVR_DIR "ps5-fg-patch-pro-mode): the Pro check stays the game's, \"%s\" "
                        "is not applied - PSSR alone is taken out\n", GP_TAB[i].name);
                want[i] = 0;
            } else if (!want[i]) {
                want[i] = 1;
                if (!said)
                    out("game patches: \"%s\" switched on automatically (frame generation uses the non-PSSR upscaler; "
                        VIVR_DIR "ps5-fg-keep-pssr turns this off, experimental)\n", GP_TAB[i].name);
            }
        }
        n += want[i];
    }
    if (!said && vr)
        out("game patches: VR launch: the VR set on by itself: %s%s%s%s%s%s%s\n", vr_on[0] ? vr_on : "none",
            vr_off[0] ? " (switched off for VR: " : "", vr_off, vr_off[0] ? ")" : "",
            vr_pro_out[0] ? " (a PS5 Pro's default leaves out: " : "", vr_pro_out,
            vr_pro_out[0] ? "; " VIVR_DIR "ps5-fg-patch-<id>-on puts one in)" : "");
    /* 120 Hz FORCED (the menu) with no frame-rate patch: as shipped the game moves its world on by a fixed step per
     * frame, timed for 30 fps, and frame generation's 40 -> 120 would run it a third too fast (Peynirli's report,
     * reproduced on the owner's Pro 2026-12-01). "40 LOCK" goes on by itself then - unless a frame-rate patch of the
     * player's own XML is switched on (every one writes the game's frame step at GP_STEP_SITE). The module keeps the
     * game at the rate it is timed for either way (loop_label_inline.inc, game_fps_read). Not at a VR launch: the
     * patch makes the game time its world by its measured frame time, which jitters against the headset's even 30
     * frames (3 refreshes each); the stock game's fixed 1/30 s step matches them - the AUTO preset forces 120 Hz, so
     * this came on for VR too */
    if (!fps && !vr && gp_on("120hz") && !up_wants_site(GP_STEP_SITE, 4))
        for (int i = 0; i < GP_COUNT; i++)
            if (strcmp(GP_TAB[i].id, "fps-40") == 0 && !want[i]) {
                want[i] = 1;
                n++;
                if (!said)
                    out("game patches: 120 Hz output is FORCED and no frame-rate patch is on: \"%s\" switched on "
                        "automatically - as shipped the game is timed for 30 fps and runs fast at 40 (the menu's Frame "
                        "rate picks another)\n", GP_TAB[i].name);
            }
    /* the PS Patch System's own "120 Hz forced" (its Settings): the TV at 120 Hz from launch, where the stock game's
     * 30 fps lock (every second vblank) lets it run 60 fps - twice its speed, as it steps its world per frame - until
     * frame generation's limiter is in (console 2026-12-05: 1.6-2.6x on the flat screen before the headset's picture,
     * 1.0x with it off) */
    if (!said && up_psp_forces_120hz()) {
        int lock = up_wants_site(GP_STEP_SITE, 4);
        for (int i = 0; i < GP_COUNT && !lock; i++)
            lock = want[i] && gp_is_fps(GP_TAB[i].id);
        if (!lock)
            out("WARNING: the PS Patch System forces 120 Hz (its Settings: apply_120hz_videoout in " UP_PSP_GLOBAL
                ") - with no frame-rate patch the game runs 60 fps, twice its speed, from its launch until frame "
                "generation holds it (about 10 s after the world loads). Turn that setting off: frame generation "
                "switches to 120 Hz itself on the TV once it holds the game\n");
    }
    if (!said) {
        out("game patches: this console's direct memory %lld MiB -> %s\n", (long long)dms_mib,
            model == GP_MODEL_BASE ? "base PS5" : model == GP_MODEL_PRO ? "PS5 Pro" : "not known (nothing automatic)");
        if (keep && model == GP_MODEL_BASE)
            out("PSSR: " VIVR_DIR "ps5-fg-keep-pssr is there, but a base PS5 has no PSSR - nothing changes\n");
    }
    said = 1;
    const int restore = pssr == GP_PSSR_RESTORE;
    if (!n && !restore && !up_want) {
        out("game patches: none switched on\n");
        memset(g_gp_in, 0, sizeof(g_gp_in));
        gp_write_state(pid);
        up_write_list();
        return 1;
    }
    uint8_t cur[256]; /* the longest built-in line: 192 bytes (fp-fov-vr) */
    if (rd((pid_t)pid, base + GP_PSSR_STUB, cur, 16) != 0) /* readable yet? (the code; the patches' sites are in it) */
        return 0;
    for (int i = 0; i < GP_COUNT; i++)
        if (want[i] && rd((pid_t)pid, base + GP_TAB[i].lines[0].addr - GP_BASE, cur, GP_TAB[i].lines[0].len) != 0)
            return 0;
    const int stopped = (kill(pid, SIGSTOP) == 0);
    if (stopped)
        for (int i = 0; i < 50 && proc_stopped(pid) != 1; i++)
            sleep_ms(2);
    char done[256] = "";
    int applied = 0;
    memset(g_gp_in, 0, sizeof(g_gp_in));
    for (int i = 0; i < GP_COUNT; i++) {
        if (!want[i])
            continue;
        const struct gp_patch *p = &GP_TAB[i];
        uint32_t orig = 0, already = 0;
        for (uint32_t l = 0; l < p->nlines; l++) {
            const struct gp_line *ln = &p->lines[l];
            if (rd((pid_t)pid, base + ln->addr - GP_BASE, cur, ln->len) != 0)
                break;
            orig += memcmp(cur, ln->orig, ln->len) == 0;
            already += memcmp(cur, ln->patch, ln->len) == 0;
        }
        const char *what;
        if (already == p->nlines) {
            what = "already in place";
            g_gp_in[i] = 1;
        } else if (g_gp_profile == VR_QSSR_40 && gp_is_fps(p->id) &&
                   (orig != p->nlines || !stopped || proc_stopped(pid) != 1))
            what = "SKIPPED: VR 40 needs all original sites and a stopped game";
        else if (orig + already != p->nlines)
            what = "SKIPPED: the game's bytes differ (another build or another patch)";
        else {
            /* every line in 64-byte pieces (up_write: wr() refuses more), and all of it put back when one fails - a
             * hook written without its code in the padding would crash the game (console 2026-12-10: the first-person
             * code lines, 156 and 192 bytes, failed whole while their jumps went in) */
            uint32_t ok = 0;
            for (; ok < p->nlines; ok++) {
                const struct gp_line *ln = &p->lines[ok];
                if (memcmp(ln->orig, ln->patch, ln->len) != 0 &&
                    up_write((pid_t)pid, base + ln->addr - GP_BASE, ln->patch, ln->len) != 0)
                    break;
            }
            if (ok != p->nlines)
                for (uint32_t l = 0; l <= ok && l < p->nlines; l++)
                    (void)up_write((pid_t)pid, base + p->lines[l].addr - GP_BASE, p->lines[l].orig, p->lines[l].len);
            what = ok == p->nlines ? "applied" : "FAILED to write (the game's bytes put back)";
            if (ok == p->nlines) {
                g_gp_in[i] = 1;
                applied++;
                if (strlen(done) + strlen(p->id) + 3 < sizeof(done))
                    snprintf(done + strlen(done), sizeof(done) - strlen(done), "%s%s", done[0] ? ", " : "", p->id);
            }
        }
        out("game patches: %s (%u sites): %s\n", p->name, p->nlines, what);
    }
    if (restore)
        gp_pssr_restore((pid_t)pid, base);
    up_apply((pid_t)pid, base, want);
    if (stopped)
        for (int i = 0; i < 10; i++) {
            kill(pid, SIGCONT);
            sleep_ms(3);
            if (proc_stopped(pid) == 0)
                break;
        }
    out("game patches: %d applied%s%s\n", applied, applied ? ": " : "", done);
    gp_write_state(pid);
    up_write_list();
    return 1;
}
