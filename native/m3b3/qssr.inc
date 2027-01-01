// SPDX-License-Identifier: GPL-3.0-or-later
// Native Mfsr2b ABI adapted from PS5_Vulkan runtime/qssr (MIT,
// Copyright (C) 2026 Mihawk) and Longshot's qssr_stream (GPL-3.0-or-later).
// Projection, mask and history handling informed by Clippy95/VI.QSSR
// (17dc300), checked against the local 01.002.001 renderer. No RADV,
// vkQueueWaitIdle, independent submit or second reconstruction of the display copy.
#include "qssr_spv.h"
#include "qssr_packets.h"

extern "C" int sceKernelLoadStartModule(const char *, size_t, const void *, uint32_t, const void *, int *);
extern "C" int32_t sceKernelReleaseDirectMemory(int64_t, size_t);

struct QssrSwVersion
{
    size_t size;
    char text[28];
    uint32_t version;
};
extern "C" int sceKernelGetSystemSwVersion(QssrSwVersion *);

namespace vq
{
constexpr const char *path = VR_MODULE_FILE;
constexpr const char *logfile = VIVR_DIR "ps5-worker.txt";
static unsigned iw, ih, ow, oh, pixels, planes, workspace;
constexpr unsigned block = 0x40000, stride = block + 0x10000;
static_assert(CMD_RING == 8);
struct Commands
{
    uint32_t *bottom, *top, *up, *down;
    uintptr_t callback, data;
    uint32_t reserved, padding;
};
struct Parameters
{
    uintptr_t images[6];
    float exposure;
    uint32_t x, y, w, h;
    float jx, jy, sx, sy, ox, oy, nearZ, farZ;
    uint32_t reset, options;
    float sharpness;
    uint32_t pad[4];
};
static_assert(sizeof(Parameters) == 128 && offsetof(Parameters, reset) == 0x64 &&
              offsetof(Parameters, options) == 0x68 && offsetof(Parameters, sharpness) == 0x6c &&
              offsetof(Parameters, jx) == 0x44);
struct Quality
{
    bool enabled, exposure, match, history, reversed, direct, hybrid, stockMasks;
    float detail;
};
static Quality quality;
static unsigned passCount() { return quality.history ? 3u : 2u; }
static unsigned textureCount() { return quality.history ? 5u : 4u; }
using Dispatch = int32_t (*)(const void *, Commands *, const void *);
static Dispatch dispatch;
static void *context;
static VkPipeline pipeline;
static VkPipelineLayout layout;
static VkDescriptorSet set;
static uint8_t *memory;
static bool ready;
struct Pass
{
    uint32_t words[128];
    uint32_t *binding[5];
    unsigned count;
};
struct Slot
{
    Pass pass[3];
    bool copied;
    bool busy;
};
static Slot slots[CMD_RING];
struct Table
{
    uint32_t stage, set, dword, low, high;
    const uint32_t *words;
    size_t bytes;
};
extern "C" uint32_t ps5vk_debug_descriptor_tables(VkDevice, Table *, uint32_t);
static void describe(uint32_t *, unsigned, unsigned, unsigned, unsigned, unsigned);
static uint32_t *slotData(unsigned i)
{
    const uintptr_t base = (uintptr_t(memory + workspace) + 65535) & ~uintptr_t(65535);
    return reinterpret_cast<uint32_t *>(base + stride * i);
}
// Read only after the GPU completed this MOTION block. The early serial
// distinguishes fresh QSSR data from menus, fallbacks and multi-apply frames.
// Sampling tells us if inputs changed, not which render caused a mismatch.
static void checkInputs(uint64_t seq)
{
    if (!g_fg_check_on || !g_fg_check)
        return;
    uint32_t *p = g_fg_check + 160u + (seq & 7u) * 80u;
    ps5vk_flush_cpu_cache(p, 80u * 4u);
    static unsigned blocks, usable, mismatch, duplicate, damaged, depth, motion, moving, geometry, invalid;
    if (p[0] != uint32_t(seq))
        return;
    if (!p[2])
    {
        mismatch++;
        duplicate += p[6] != 0;
    }
    else
    {
        usable += p[5] != 0;
        damaged += p[5] == 0;
        for (unsigned j = 0; j < 64; ++j)
        {
            const unsigned sample = p[16 + j];
            depth += sample & 1;
            motion += (sample >> 1) & 1;
            geometry += (sample >> 2) & 1;
            moving += (sample >> 3) & 1;
            invalid += (sample >> 4) & 1;
        }
    }
    if (++blocks == 30)
    {
        flog(logfile, "QSSR inputs: block %llu early frame %u, early usable %u damaged %u unmatched %u (duplicate %u), "
                      "late vs early %u probes, depth match %u motion match %u non-sky %u moving %u invalid %u, "
                      "overlapping calls %llu total\n",
             (unsigned long long)seq, p[3], usable, damaged, mismatch, duplicate, (blocks - mismatch) * 64u,
             depth, motion, geometry, moving, invalid, (unsigned long long)__atomic_load_n(&g_mv_overlaps, __ATOMIC_RELAXED));
        blocks = usable = mismatch = duplicate = damaged = depth = motion = moving = geometry = invalid = 0;
    }
}
// The host helper validates the eight QSSR exports and packages them
// for VI. No per-build file fingerprint is required in the render process.
static const char *failure(const char *reason, int code)
{
    __atomic_store_n(&g_vr_q_error, unsigned(code), __ATOMIC_RELAXED);
    return reason;
}

static bool makePipeline(VkDevice dev, VkBuffer storage)
{
    const VkDescriptorType tex = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, buf = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    VkDescriptorSetLayoutBinding bindings[8] = {};
    for (unsigned i = 0; i < 7; ++i)
        bindings[i] = {i, i < 4 ? tex : buf, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo di{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    bindings[7] = {7, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    di.bindingCount = quality.history ? 8 : 7;
    di.pBindings = bindings;
    VkDescriptorSetLayout dsl{};
    if (vkCreateDescriptorSetLayout(dev, &di, nullptr, &dsl))
        return false;
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT, 0, 20};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount = li.pushConstantRangeCount = 1;
    li.pSetLayouts = &dsl;
    li.pPushConstantRanges = &range;
    if (vkCreatePipelineLayout(dev, &li, nullptr, &layout))
        return false;
    VkDescriptorPoolSize sizes[] = {{tex, 4}, {buf, 3}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}};
    VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pi.maxSets = 1;
    pi.poolSizeCount = quality.history ? 3 : 2;
    pi.pPoolSizes = sizes;
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    if (vkCreateDescriptorPool(dev, &pi, nullptr, &ai.descriptorPool))
        return false;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &dsl;
    if (vkAllocateDescriptorSets(dev, &ai, &set))
        return false;
    fg_writer w;
    w.begin(set);
    for (auto v : g_mv_views)
        w.image(tex, v);
    w.image(tex, g_fg_dil);
    w.buffer(storage, workspace);
    w.buffer(g_fg_tags, FG_TAG_BYTES);
    // The QSSR input and the MOTION snapshot run in that order on
    // VI's graphics stream. The scatter key buffer is dead between them.
    w.buffer(g_fg_keys, g_fg_keys_bytes);
    if (quality.history)
        w.image(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, g_fg_stab[0]);
    w.commit(dev);
    VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    si.codeSize = quality.history ? sizeof(g_qssr_history_spv) : sizeof(g_qssr_spv);
    si.pCode = quality.history ? g_qssr_history_spv : g_qssr_spv;
    VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.layout = layout;
    ci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    ci.stage.pName = "main";
    if (vkCreateShaderModule(dev, &si, nullptr, &ci.stage.module))
        return false;
    VkResult r = vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &ci, nullptr, &pipeline);
    vkDestroyShaderModule(dev, ci.stage.module, nullptr);
    return r == VK_SUCCESS;
}

// Record once on the worker. Each private command buffer owns its tables
// for the life of the game. Identify entries by exact dummy descriptors
// instead of assuming compiler binding offsets. No Vulkan on the render thread.
static bool prepare(VkDevice dev)
{
    VkCommandBuffer cmd[CMD_RING * 3]{};
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = g_pool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = CMD_RING * passCount();
    if (vkAllocateCommandBuffers(dev, &ai, cmd))
        return false;
    VkImageView views[]{g_mv_views[0], g_mv_views[1], g_mv_views[2], g_fg_dil, g_fg_stab[0]};
    uint32_t tags[5][8]{};
    for (unsigned i = 0; i < textureCount(); ++i)
    {
        describe(tags[i], 256 * i, 8, 8, 0x47, 0xfac);
        ps5vk_ps5_set_raw_view(views[i], tags[i]);
    }
    const auto build = [&](VkCommandBuffer c, unsigned index, unsigned phase)
    {
        Pass &pass = slots[index].pass[phase];
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        if (vkBeginCommandBuffer(c, &begin))
            return false;
        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, nullptr);
        const unsigned operation = phase == 2 ? 3u : (phase && g_fg_check_on ? 2u : phase);
        const uint32_t pc[] = {operation | (quality.reversed ? 4u : 0u) | (quality.direct ? 8u : 0u) |
                               (quality.hybrid ? 16u : 0u),
                               index, iw, ih, planes / 4};
        vkCmdPushConstants(c, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), pc);
        vkCmdDispatch(c, phase == 2 ? ow / 8 : phase ? 1 : (iw + 7) / 8,
                         phase == 2 ? oh / 8 : phase ? 1 : (ih + 7) / 8, 1);
        Table t{};
        const unsigned tables = ps5vk_debug_descriptor_tables(dev,&t,1);
        const int ended = vkEndCommandBuffer(c);
        if (tables != 1 || !t.words || t.set || t.bytes > 4096 || t.low != uint32_t(uintptr_t(t.words)) || ended)
        {
            flog(logfile,"QSSR: table check failed, count %u set %u bytes %zu end %d\n",tables,t.set,t.bytes,ended);
            return false;
        }
        for (unsigned i = 0; i < textureCount(); ++i)
        {
            for (size_t j = 0; j + 8 <= t.bytes / 4; ++j)
                if (!memcmp(t.words + j, tags[i], 32))
                {
                    if (pass.binding[i])
                        return false;
                    pass.binding[i] = const_cast<uint32_t *>(t.words + j);
                }
            if (!pass.binding[i]) {
                flog(logfile,"QSSR: missing binding %u in %zu table bytes, phase %u\n",i,t.bytes,phase);
                return false;
            }
        }
        const unsigned n = ps5vk_ps5_build_inline(c, pass.words, 128, nullptr, 0, slotData(index) + block / 4, 1);
        // Keep only the compute state, dispatch and partial flush. The native
        // pass uses its own fences, independent of the worker's later blocks.
        for (unsigned i = 0; i < n;)
        {
            const unsigned k = length(pass.words[i]);
            if (k > n - i)
                return false;
            if (op(pass.words[i]) == 0x15)
            {
                if (k != 5 || i + 7 > n || pass.words[i + 5] != 0xc0004600 || pass.words[i + 6] != 0x407)
                    return false;
                pass.count = i + 7;
                return true;
            }
            if (op(pass.words[i]) != 0x76)
                return false;
            i += k;
        }
        return false;
    };
    bool ok = true;
    for (unsigned i = 0; ok && i < ai.commandBufferCount; ++i)
        ok = build(cmd[i], i / passCount(), i % passCount());
    for (unsigned i = 0; i < textureCount(); ++i)
        ps5vk_ps5_set_raw_view(views[i], nullptr);
    flog(logfile, "QSSR: preparation tables %s, input %u words, probe %u words\n", ok ? "ready" : "failed",
         slots[0].pass[0].count, slots[0].pass[1].count);
    return ok;
}

// After the eyes, before Hmd2. The context and planes live for the game,
// as do MOTION's buffers. Roll back direct memory if setup fails.
static const char *start(VmaAllocator allocator)
{
    if (!g_vr_profile_supported || !vr_profile_qssr(g_vr_profile))
        return "QSSR requires a Base PS5 or Slim";
    if (!g_vr_eye || !g_fg_ready || !g_fgc_ok || !g_cmd_ring_ok || !vr_hmd_present())
        return "missing headset, MOTION or command ring";
    g_fg_check_on = data_flag(VR_TIMING_FLAG);
    iw = g_vr_scene.iw;
    ih = g_vr_scene.ih;
    ow = g_vr_scene.ow;
    oh = g_vr_scene.oh;
    if (oh == 2160 && (!vr_qssr_4k(g_vr_scene) || !g_vr_4k_patch))
        return "4K scene patch not verified for this launch";
    if (!iw || iw > g_fg_cap_w || !ih || ih > g_fg_cap_h) // the early copy lives in the ring's key buffer
        return "motion scratch extent";
    pixels = iw * ih;
    if (g_vr_scene_verified && vr_qssr_picture(g_vr_profile, g_vr_scene) &&
        vr_read_number(VR_Q_QUALITY, 1, 0, 1) == 1)
    {
        quality.enabled = true;
        quality.exposure = vr_read_number(VR_Q_EXPOSURE, 1, 0, 1) == 1;
        quality.match = vr_read_number(VR_Q_JITTER, 1, 0, 1) == 1;
        quality.detail = vr_read_number(VR_Q_DETAIL, 15, 0, 100) * .01f;
        quality.history = vr_read_number(VR_Q_HISTORY, 1, 0, 1) == 1;
        const int input = int(vr_read_number(VR_Q_INPUT, VR_INPUT_REVERSED, 0, VR_INPUT_HYBRID));
        quality.hybrid = input == VR_INPUT_HYBRID;
        quality.direct = input == VR_INPUT_NATIVE || quality.hybrid;
        quality.stockMasks = vr_read_number(VR_Q_MASK, 0, 0, 1) == 1;
        quality.reversed = input != VR_INPUT_LINEAR;
        const int eye = int(vr_read_number(VR_Q_EYE, 50, -1, 100));
        __atomic_store_n(&g_vr_q_eye, eye, __ATOMIC_RELAXED);
        flog(logfile, "QSSR: enhanced, inputs %d, exposure %d, jitter match %d, scene %.2f eye %d, history %d\n",
             input, int(quality.exposure), int(quality.match), double(quality.detail), eye, int(quality.history));
    }
    planes = planeBytes(pixels, quality.direct, quality.hybrid); // early stereo copy lives independently in MOTION scratch
    // A CPU write to a new slot must not dirty a neighbour's GPU result.
    workspace = planes + 64u * CMD_RING;
    if (pixels % 64 || planes % 256)
        return "unaligned plane size";
    struct stat input{};
    if (stat(path, &input) != 0 || !S_ISREG(input.st_mode))
        return "QSSR module missing at " VIVR_DIR "libScePsmlMfsr2b.prx";
    QssrSwVersion sw{};
    sw.size = sizeof(sw);
    const int swrc = sceKernelGetSystemSwVersion(&sw);
    flog(logfile, "QSSR: system version %#x rc %#x, scene %ux%u to %ux%u\n", sw.version, swrc, iw, ih, ow, oh);
    int status = 0;
    const int handle = sceKernelLoadStartModule(path, 0, nullptr, 0, nullptr, &status);
    vr_module_info info{};
    info.size = sizeof(info);
    const int irc = handle < 0 ? -1 : sceKernelGetModuleInfo(handle, &info);
    flog(logfile, "QSSR: module handle %#x status %#x info %#x name %.64s segments %u text %#x\n", handle, status, irc,
         info.name, info.nseg, info.seg[0].size);
    if (handle < 0)
        return failure("module load failed", handle);
    if (status < 0)
        return failure("module start failed", status);
    if (irc)
        return failure("module info failed", irc);
    // Keep the loaded-image guard before calling any fixed entry point.
    if (!info.nseg || !info.seg[0].addr || info.seg[0].size < 0x150 ||
        strncmp(info.name, "libScePsmlMfsr2b.prx", sizeof(info.name)) != 0)
        return "unexpected loaded QSSR module or text segment";
    const uintptr_t base = info.seg[0].addr;
    using Init = int32_t (*)();
    using ContextOp = int32_t (*)(void *, const void *, const void *, const void *);
    using Release = int32_t (*)(void *);
    const auto init = reinterpret_cast<Init>(base + 0xd0);
    const auto requirements = reinterpret_cast<ContextOp>(base + 0x110);
    const auto create = reinterpret_cast<ContextOp>(base + 0x120);
    const auto release = reinterpret_cast<Release>(base + 0x130);
    dispatch = reinterpret_cast<Dispatch>(base + 0x140);
    alignas(64) uint64_t args[8]{}, req[6]{};
    args[5] = ow | (oh << 16);
    int rc = init();
    if (!rc)
        rc = requirements(req, args, nullptr, nullptr);
    flog(logfile, "QSSR: init/requirements %#x, context %llu bytes, alignment %llu\n", rc, (unsigned long long)req[0],
         (unsigned long long)req[1]);
    if (rc)
        return failure("module initialization or requirements failed", rc);
    if (!vr_qssr_context_ok(g_vr_scene, req[0], req[1]) || req[2] != 1)
        return "unsupported context";
    const int mode = quality.enabled ? int(vr_read_number(VR_Q_WORK, VR_WORK_FULL, 0, VR_WORK_INPUT)) : VR_WORK_FULL;
    unsigned workW, workH;
    alignas(64) ContextSettings settings{};
    const ContextSettings *selected = nullptr;
    if (vr_qssr_work(g_vr_scene, mode, &workW, &workH))
    {
        settings = {4, uint16_t(workW), uint16_t(workH), -1, 1, {}};
        alignas(64) uint64_t compact[6]{};
        const int result = requirements(compact, args, &settings, nullptr);
        if (!result && vr_qssr_compact_ok(compact[0], compact[1], compact[2], req[0]))
        {
            selected = &settings;
            memcpy(req, compact, sizeof(req));
        }
        else
        {
            flog(logfile, "QSSR: working %ux%u rejected rc %#x bytes %llu align %llu blocks %llu, using full\n",
                 workW, workH, result, (unsigned long long)compact[0], (unsigned long long)compact[1],
                 (unsigned long long)compact[2]);
            workW = ow;
            workH = oh;
        }
    }
    flog(logfile, "QSSR: working %ux%u, %s context %llu bytes, staging %u bytes\n",
         workW, workH, selected ? "compact" : "full", (unsigned long long)req[0], planes);
    g_vr_q_work_h = selected ? workH : 0;
    const uint64_t available = vr_log_free_dmem("before QSSR");
    const uint64_t need = VR_HMD2_RESERVE + req[0] + workspace + 65536 + CMD_RING * stride;
    if (oh == 2160)
        flog(logfile, "QSSR: experimental 720p to 4K, largest extent %llu bytes, need at least %llu including Hmd2\n",
             (unsigned long long)available, (unsigned long long)need);
    if (available < need)
        return "keeping Hmd2 memory free";
    int64_t phys = -1;
    rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), req[0], req[1], 12, &phys);
    if (rc || phys < 0)
        return failure("context allocation", rc);
    alignas(64) uint64_t record[] = {uint64_t(phys), req[0]};
    args[2] = uintptr_t(record);
    args[3] = 1;
    rc = create(&context, args, selected, nullptr);
    if (rc || !context)
    {
        flog(logfile,"QSSR: createContext failed %#x\n",rc);
        sceKernelReleaseDirectMemory(phys, req[0]);
        return failure("createContext", rc);
    }
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = workspace + stride * CMD_RING + 0x10000;
    bi.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    VmaAllocationCreateInfo aci{};
    aci.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;
    aci.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
    VmaAllocation alloc{};
    VmaAllocationInfo map{};
    VkBuffer storage{};
    const VkResult allocated = vmaCreateBuffer(allocator, &bi, &aci, &storage, &alloc, &map);
    const bool mappedOK = allocated == VK_SUCCESS && map.pMappedData && !(uintptr_t(map.pMappedData) & 255) &&
                          !(uintptr_t(map.pMappedData) >> 48);
    const bool pipelineOK = mappedOK && makePipeline(g_vkdevice, storage);
    flog(logfile, "QSSR: createContext %#x, planes %u, allocation %d, mapping %d, pipeline %d\n", rc, planes,
         int(allocated), int(mappedOK), int(pipelineOK));
    if (pipelineOK && vr_log_free_dmem("after QSSR") >= VR_HMD2_RESERVE)
    {
        memory = static_cast<uint8_t *>(map.pMappedData);
        memset(memory + planes, 0, workspace - planes);
        ps5vk_flush_cpu_cache(memory + planes, workspace - planes);
        if (prepare(g_vkdevice) && vr_log_free_dmem("native QSSR tables") >= VR_HMD2_RESERVE)
            return nullptr;
    }
    if (storage)
        vmaDestroyBuffer(allocator, storage, alloc);
    release(context);
    sceKernelReleaseDirectMemory(phys, req[0]);
    context = nullptr;
    return "planes, pipeline or Hmd2 reserve";
}

static void boot(void *arg)
{
    lsfg_heap_scope(1);
    const char *reason = start(*static_cast<VmaAllocator *>(arg));
    lsfg_heap_scope(-1);
    if (reason)
    {
        vr_disable_output(reason);
    }
    __atomic_store_n(&g_fg_early_ready, !reason, __ATOMIC_RELEASE);
    __atomic_store_n(&ready, !reason, __ATOMIC_RELEASE);
    flog(logfile, "QSSR: %s (%s)\n", !reason ? "ready" : "VR disabled, TV only",
         reason ? reason : "native scene to game UAV");
}

// Linear, single-mip, uncompressed GFX10 descriptors. Widths are
// multiples of 64 so every row starts on a 256 byte boundary.
static void describe(uint32_t *d, unsigned offset, unsigned w, unsigned h, unsigned fmt, unsigned channels)
{
    const uintptr_t a = uintptr_t(memory + offset);
    d[0] = uint32_t(a >> 8);
    d[1] = uint32_t(a >> 40) | (fmt << 20) | (((w - 1) & 3) << 30);
    d[2] = ((w - 1) >> 2) | ((h - 1) << 14) | 0x80000000u;
    d[3] = 0x90000000u | channels;
    d[5] = 0x00400000u;
}

// The fallback apply (01.002.001, VA 0x62eae60) binds the view saved
// from self+0x60 at +0xd0d to the output UAV slot (+0x160a). The optional
// follow-up swaps sets at +0x1c4e. Capture the original pair before apply.
static bool mapped(uintptr_t a, size_t n, unsigned access = 1)
{
    void *lo = nullptr, *hi = nullptr;
    uint32_t prot = 0;
    return sceKernelQueryMemoryProtection && a >= 0x10000 && a < 0x800000000000ull && n <= 0x100000 &&
           !sceKernelQueryMemoryProtection(reinterpret_cast<void *>(a), &lo, &hi, &prot) && (prot & access) == access &&
           uintptr_t(lo) <= a && a + n <= uintptr_t(hi);
}
static uint64_t field(uint64_t obj, unsigned off)
{
    return mv_plausible(obj) && mapped(obj + off, 8) ? mv_ld(obj, off) : 0;
}
static bool view(uint64_t obj, uint32_t *dst)
{
    const auto p = field(obj, 0x18);
    if (!mapped(p, 32))
        return false;
    memcpy(dst, reinterpret_cast<const void *>(p), 32);
    return true;
}
static dcbp_head *renderHead()
{
    const uintptr_t fs = dcbp_fs();
    if (fs < 0x10028 || !mapped(fs - 0x28, 8))
        return nullptr;
    const auto ctx = mv_ld(fs - 0x28, 0);
    if (!mv_plausible(ctx) || !mapped(ctx + 0x12610, 0x38, 3))
        return nullptr;
    return reinterpret_cast<dcbp_head *>(ctx + 0x12610);
}

static uint64_t calls, accepted, completed, lastCut, lastTime, misses;
struct Target
{
    dcbp_head *cb;
    dcbp_head before;
    uint32_t uav[8], srv[8], history[8];
    bool extra, masks, copy, needsHistory;
};
// 01.002.001 TAA binds the current history UAV and rotates its selectors
// at the frame boundary. Only use the matching pair for this invocation.
static bool captureHistory(Target &t, uint64_t self)
{
    if (!quality.history || t.extra || !mapped(self, 0x298))
        return false;
    const auto *v = reinterpret_cast<const uint8_t *>(self);
    unsigned index = v[0x1d0];
    const unsigned mode = *reinterpret_cast<const uint32_t *>(v + 0x9c);
    // The title restores unscaled history only in mode zero.
    t.needsHistory = mode == 0;
    if (calls < 2)
        flog(logfile, "QSSR picture: history mode %u selectors %u/%u\n", mode, index, unsigned(v[0x1d1]));
    if (!t.needsHistory || index > 1 || v[0x1d1] != (index ^ 1))
        return false;
    const auto resource = field(mv_ld(self, 0x278 + 8 * index), 8);
    const auto writeView = mv_ld(self, 0x288 + 8 * index);
    uint32_t read[8]{};
    const bool paired = resource && field(writeView, 8) == resource;
    const bool writable = view(writeView, t.history);
    const bool sampled = view(field(resource, 0x28), read);
    if (calls < 2)
        flog(logfile, "QSSR picture: history pair %d write %d read %d, formats %u/%u, dimensions %#x/%#x, "
                      "layout %#x/%#x, mip %#x, tiling %#x, metadata %d\n",
             int(paired), int(writable), int(sampled), t.history[1] >> 20 & 511, read[1] >> 20 & 511,
             t.history[2], read[2], t.history[3], read[3], t.history[4], t.history[5],
             int(t.history[6] || t.history[7] || read[6] || read[7]));
    return paired && writable && sampled && historyPair(g_mv_words, t.uav, t.history, read, iw, ih, ow, oh);
}
static bool capture(Target &t, uint64_t self)
{
    t.cb = renderHead();
    if (!t.cb)
        return false;
    t.before = *t.cb;
    const auto resource = field(mv_ld(self, 0x58), 8), uav = mv_ld(self, 0x60);
    t.extra = *(const uint8_t *)(self + 0x98) == 1;
    const auto owner = field(uav, 8);
    const bool haveUav = view(uav, t.uav);
    const bool haveSrv = view(field(resource, 0x28), t.srv);
    if (calls == 0)
        flog(logfile, "QSSR: output resource %#llx, UAV owner %#llx, views %d/%d\n", (unsigned long long)resource,
             (unsigned long long)owner, int(haveUav), int(haveSrv));
    if (calls == 0)
        flog(logfile, "QSSR: output descriptor %08x %08x %08x %08x %08x %08x %08x %08x\n", t.uav[0], t.uav[1], t.uav[2],
             t.uav[3], t.uav[4], t.uav[5], t.uav[6], t.uav[7]);
    if (!resource || owner != resource || !haveUav || !haveSrv)
        return false;
    if (t.extra)
    {
        const auto alt = mv_ld(self, 0x88);
        const auto src = alt ? field(alt, 8) : field(mv_ld(self, 0x68), 8);
        if (src && src != resource)
            return false;
    }
    if (!surfaces(g_mv_words, t.uav, t.srv, iw, ih, ow, oh))
        return false;
    if (quality.enabled)
    {
        if (t.extra || (g_mv_in[12] & 255u) > 1u)
            return false; // auxiliary view or unknown mask contract belongs to GTA
        t.masks = (g_mv_in[12] & 255u) == 1;
        if (t.masks && (!g_mv_in[14] || !g_mv_in[17]))
            return false;
        t.needsHistory = quality.history;
        t.copy = captureHistory(t, self);
    }
    return true;
}

// VIVR's ps5vk release/wait, private to the slot. The final marker
// protects both descriptor tables and the constants in the module block.
static void barrier(uint32_t *&p, uintptr_t a, unsigned v)
{
    const uint32_t lo = uint32_t(a), hi = uint32_t(a >> 32);
    const uint32_t b[] = {0xc0064900, 0xc52d, 0x20000000, lo, hi, v,   0,   0,   0xc0079300,
                          0x06000015, lo,     hi,         v,  0,  ~0u, ~0u, 0x40};
    memcpy(p, b, sizeof(b));
    p += 17;
}
static void stamp(uint32_t *&p, uintptr_t a)
{
    const uint32_t b[] = {0xc0064900, 0x0030c528, 0x63000000, uint32_t(a), uint32_t(a >> 32), 0, 0, 0};
    memcpy(p, b, sizeof(b));
    p += 8;
}

static bool previous, stopped;
static uint64_t copies, masked, skippedPrep, auxiliary;
static uint32_t lastFlip;
static const char *reconstruct(const Target &t, uint64_t self, bool draw)
{
    auto &cb = *t.cb;
    const auto begin = uintptr_t(t.before.up), end = uintptr_t(cb.up), limit = uintptr_t(cb.down);
    if (cb.bottom != t.before.bottom || cb.top != t.before.top || begin < uintptr_t(cb.bottom) || begin >= end ||
        end - begin > 0x10000 || limit <= end || limit > uintptr_t(cb.top) || ((begin | end | limit) & 3) ||
        !mapped(begin, end - begin, 3))
        return "apply crossed a segment or command span unavailable";
    const unsigned n = unsigned((end - begin) / 4);
    Plan r;
    const bool recognized = plan(t.before.up, n, t.extra, r, iw, ih, ow, oh);
    if (!recognized || !calls)
    {
        if (calls % 900 == 0)
        {
            unsigned at = 0, passes = 0;
            char text[224] = {};
            for (unsigned i = 0; i < n && at < sizeof(text) - 32;)
            {
                const unsigned k = sizeOf(t.before.up[i]), code = op(t.before.up[i]);
                if (k > n - i)
                    break;
                if (code == 0x15 && k == 5)
                {
                    ++passes;
                    at += snprintf(text + at, sizeof(text) - at, " %ux%u", t.before.up[i + 1], t.before.up[i + 2]);
                }
                else
                    at += snprintf(text + at, sizeof(text) - at, " %02x/%u", code, k);
                i += k;
            }
            flog(logfile, "QSSR: apply layout %u words, first packets (%u grids seen):%s\n", n, passes, text);
        }
        if (!recognized)
            return "unrecognized apply dispatches";
    }
    if (!draw)
        return "stock layout matched, QSSR unavailable";
    // When the game also needs its auxiliary outputs, retain both
    // original dispatches and append QSSR colour only. Never supply
    // those handles as a particle mask or reuse them across frames.
    const bool retain = t.masks || (t.needsHistory && !t.copy);
    const auto policy = retain ? StockWork::KeepBoth :
                        quality.direct && canSkipPrep(t.before.up, n, r) ?
                        StockWork::SkipBoth : StockWork::ResolveOnly;
    if (retain && r.at + 5 != n)
        return "stock mask or history pass has follow-up work";
    const unsigned index = unsigned(accepted % CMD_RING);
    Slot &s = slots[index];
    uint32_t *cmd = slotData(index);
    uint64_t *sync = reinterpret_cast<uint64_t *>(cmd + block / 4);
    uint32_t *proof = reinterpret_cast<uint32_t *>(memory + planes) + 16 * index;
    if (s.busy)
    {
        ps5vk_flush_cpu_cache(sync, 64);
        if (*(volatile uint64_t *)sync != 4)
            return "still waiting for the oldest GPU slot";
        ps5vk_flush_cpu_cache(proof, 16);
        float rgb[3];
        memcpy(rgb, proof + 1, 12);
        if (proof[0] != 1 || !__builtin_isfinite(rgb[0]) || !__builtin_isfinite(rgb[1]) || !__builtin_isfinite(rgb[2]))
        {
            stopped = true;
            return "no finite sample from the resolved scene target";
        }
        ++completed;
        __atomic_store_n(&g_vr_q_status, VR_Q_ACTIVE, __ATOMIC_RELEASE);
        if (completed == 1 || completed % 900 == 0 || (g_vr_timing_on && completed % 30 == 0))
            flog(logfile, "QSSR: GPU completed %llu, linear %.4f %.4f %.4f, input %.3f module %.3f readback %.3f ms\n",
                 (unsigned long long)completed, double(rgb[0]), double(rgb[1]), double(rgb[2]),
                 double(sync[2] - sync[1]) * 1e-5, double(sync[3] - sync[2]) * 1e-5, double(sync[4] - sync[3]) * 1e-5);
        if (quality.enabled && (completed == 1 || completed % 900 == 0 || (g_vr_timing_on && completed % 30 == 0)))
            flog(logfile, "QSSR picture: GPU history %.3f ms, recorded copies %llu mask frames %llu aux %llu prep skipped %llu\n",
                 s.copied ? double(sync[5] - sync[4]) * 1e-5 : 0.0, (unsigned long long)copies,
                 (unsigned long long)masked, (unsigned long long)auxiliary, (unsigned long long)skippedPrep);
        s.busy = false;
    }

    alignas(64) uint32_t desc[4][16]{};
    memcpy(desc[0], t.uav, sizeof(t.uav));
    if (quality.direct)
    {
        // Read exactly the current scene, motion and depth SRVs. The
        // earlier descriptor validation checks formats, sizes and aliases.
        memcpy(desc[1], g_mv_words[2], 32);
        if (quality.hybrid)
            describe(desc[2], 0, iw, ih, 0x1d, 0x22c);
        else
            memcpy(desc[2], g_mv_words[0], 32);
        memcpy(desc[3], g_mv_words[1], 32);
    }
    else
    {
        describe(desc[1], 0, iw, ih, 0x47, 0xfac);
        describe(desc[2], pixels * 8, iw, ih, 0x1d, 0x22c);
        describe(desc[3], pixels * 12, iw, ih, 0x16, 0x204);
    }
    alignas(64) Parameters p{};
    for (unsigned i = 0; i < 4; ++i)
        p.images[i] = uintptr_t(desc[i]);
    p.exposure = p.sx = p.sy = 1;
    p.w = iw;
    p.h = ih;
    // The game copied the active eye's pixel jitter at apply+0x20f,
    // before advancing its index. The input camera carries near and far.
    memcpy(&p.jx, reinterpret_cast<const void *>(self + 0xf8), 8);
    memcpy(&p.nearZ, &g_mv_in[8], 8);
    if (!(p.jx >= -0.51f && p.jx <= 0.51f && p.jy >= -0.51f && p.jy <= 0.51f && p.nearZ >= .005f && p.nearZ <= 5.f &&
          p.farZ > p.nearZ && p.farZ <= 1000000.f))
        return "camera or jitter outside range";
    const float rawX = p.jx, rawY = p.jy;
    p.jx = dispatchJitter(rawX, quality.match);
    p.jy = dispatchJitter(rawY, quality.match);
    static unsigned effectAttempt;
    const unsigned requested = options(quality.reversed, quality.exposure, quality.detail);
    p.options = effectSubset(requested, effectAttempt);
    p.sharpness = (p.options & 8u) ? quality.detail : 0.f;
    const uint32_t flip = uint32_t(__atomic_load_n(&g_flip_seq, __ATOMIC_ACQUIRE) + 1);
    const uint64_t now = sceKernelGetProcessTime();
    p.reset = !previous || g_mv_cuts != lastCut || now - lastTime > 200000 ||
              (quality.enabled && flip != lastFlip + 1u);
    memset(cmd, 0, block + 64);
    // Ownership follows the game's flip, not the number of QSSR
    // dispatches. A skipped resolve must never shift the ring by one.
    memset(proof, 0, 16);
    proof[1] = flip;
    proof[3] = p.reset;
    ps5vk_flush_cpu_cache(proof, 16);
    Commands c{cmd, cmd + block / 4, cmd, cmd + block / 4};
    const int rc = dispatch(context, &c, &p);
    if (rc || uintptr_t(c.up) < uintptr_t(cmd) || uintptr_t(c.up) > uintptr_t(cmd) + block || (uintptr_t(c.up) & 3))
    {
        flog(logfile, "QSSR: dispatch rc %#x\n", rc);
        stopped = true;
        return failure("dispatch failed", rc);
    }
    const unsigned count = unsigned((uintptr_t(c.up) - uintptr_t(cmd)) / 4);
    unsigned words, dispatches, cursor;
    const bool metering = quality.enabled && (p.options & 2u);
    if (!inspect(cmd, count, p.reset, words, dispatches, &cursor, metering) || words > 8192)
    {
        // Log only metadata, never submit an unrecognized stream. A
        // failed attempt leaves this frame to GTA and resets the next.
        flog(logfile, "QSSR: rejected flags %#x reset %u count %u first %#x word40 %#x "
                      "cursor %u header %#x commands %u dispatches %u\n",
             p.options, p.reset, count, count ? cmd[0] : 0, count > 40 ? cmd[40] : 0, cursor,
             cursor < count ? cmd[cursor] : 0, words, dispatches);
        if (quality.enabled && !accepted && (p.options & 10u))
        {
            ++effectAttempt;
            flog(logfile, "QSSR: stock frame, retry flags %#x on next scene\n", effectSubset(requested, effectAttempt));
            return "retrying optional effects";
        }
        stopped = true;
        return "unexpected module packets";
    }
    for (unsigned k = 0; k < (t.copy ? 3u : 2u); ++k)
    {
        Pass &pass = s.pass[k];
        for (unsigned i = 0; i < textureCount(); ++i)
        {
            const uint32_t *binding = i < 3 ? g_mv_words[i] : i == 3 ? t.srv : t.copy ? t.history : t.uav;
            memcpy(pass.binding[i], binding, 32);
            ps5vk_flush_cpu_cache(pass.binding[i], 32);
        }
    }
    ps5vk_flush_cpu_cache(cmd, block + 64);
    // Scratch after the private completion line. Slot stride leaves 64 KiB.
    uint32_t *work = cmd + block / 4 + 16, *w = work;
    barrier(w, uintptr_t(sync), 1);
    stamp(w, uintptr_t(sync + 1));
    memcpy(w, s.pass[0].words, s.pass[0].count * 4);
    w += s.pass[0].count;
    barrier(w, uintptr_t(sync), 2);
    stamp(w, uintptr_t(sync + 2));
    w += copyPackets(w, cmd, count, false);
    barrier(w, uintptr_t(sync), 3);
    stamp(w, uintptr_t(sync + 3));
    memcpy(w, s.pass[1].words, s.pass[1].count * 4);
    w += s.pass[1].count;
    stamp(w, uintptr_t(sync + 4));
    if (t.copy)
    {
        memcpy(w, s.pass[2].words, s.pass[2].count * 4);
        w += s.pass[2].count;
        stamp(w, uintptr_t(sync + 5));
    }
    barrier(w, uintptr_t(sync), 4);

    const unsigned length = unsigned(w - work), need = length + r.restore + r.tail;
    if (need > 0x3ffe || limit - end < (need + 128u) * 4 || !mapped(end, (need + 1u) * 4, 3))
        return "not enough contiguous space";
    // No original packet is changed until AGC has reserved the complete
    // extension in this same segment. A declined reservation stays a NOP.
    uint32_t *ext = sceAgcCbNop(t.cb, need);
    if (ext != reinterpret_cast<uint32_t *>(end) || cb.bottom != t.before.bottom ||
        (cb.up != ext + need && cb.up != ext + need + 1) ||
        !replace(t.before.up, n, t.extra, work, length, ext, unsigned(cb.up - ext), iw, ih, ow, oh, policy))
        return "non-contiguous reservation";
    s.busy = true;
    s.copied = t.copy;
    copies += t.copy;
    masked += t.masks;
    skippedPrep += policy == StockWork::SkipBoth;
    lastFlip = flip;
    lastTime = now;
    lastCut = g_mv_cuts;
    ++accepted;
    if (quality.enabled && (accepted <= 3 || accepted % 900 == 0))
    {
        float bias;
        memcpy(&bias, reinterpret_cast<const void *>(self + 0xac), sizeof(bias));
        flog(logfile, "QSSR picture: frame %u jitter %.4f %.4f to %.4f %.4f, flags %#x, mip %.3f, "
                      "native %d, mask %d, history %d, retain TAA %d, skip prep %d\n",
             flip, double(rawX), double(rawY), double(p.jx), double(p.jy), p.options, double(bias),
             int(quality.direct), int(t.masks), int(t.copy), int(retain), int(policy == StockWork::SkipBoth));
    }
    if (retain && (accepted == 1 || accepted % 900 == 0))
        flog(logfile, "QSSR: kept original dispatches for %s on frame %u\n", t.masks ? "masks" : "history", flip);
    if ((accepted == 1 || accepted % 900 == 0) && !retain)
        flog(logfile,
             "QSSR: native TAA resolve replaced %llu, %u dispatches, jitter %.3f %.3f, Z %.4f..%.1f, reset %u, extra "
             "%d\n",
             (unsigned long long)accepted, dispatches, double(p.jx), double(p.jy), double(p.nearZ), double(p.farZ),
             p.reset, int(t.extra));
    return nullptr;
}

static uint64_t apply(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    const auto game = reinterpret_cast<mv_fn6_t>(g_mv_orig);
    const bool running = __atomic_load_n(&ready, __ATOMIC_ACQUIRE);
    if (!running)
        return game(a, b, c, d, e, f);
    Target target{};
    const bool active = !stopped && vr_active() && sceAgcCbNop && !g_dcbp_state;
    const bool valid = active && capture(target, b);
    // A native frame did not write TAA's history. Make the stock recording
    // safe to keep even if we only discover a mismatch after apply returns.
    // The original reads 0xb0 bytes. Leave the caller's inputs untouched.
    alignas(32) uint64_t fallback[22];
    if (previous)
    {
        memcpy(fallback, g_mv_in, sizeof(fallback));
        fallback[7] |= 1ull << 40;
        c = uintptr_t(fallback);
    }
    const uint64_t result = game(a, b, c, d, e, f);
    // Optional single stock frame at mask onset. The game's own pass
    // produces both masks and colour. Never drop a sustained sequence of
    // scene frames or splice partial auxiliary commands into the stream.
    static bool wasMasked;
    static uint64_t stockMasks;
    const bool gameMask = valid && stockMask(quality.stockMasks, target.masks, previous, wasMasked);
    wasMasked = valid && target.masks;
    if (gameMask && (++stockMasks == 1 || stockMasks % 120 == 0))
        flog(logfile, "QSSR: isolated stock mask frames %llu\n", (unsigned long long)stockMasks);
    const char *why = gameMask ? "stock mask frame" : valid ? reconstruct(target, b, running) :
                      target.extra ? "stock auxiliary view" : "texture contract or command buffer unavailable";
    if (active && quality.enabled && target.extra)
        ++auxiliary;
    if (!valid && active && target.cb && calls == 0)
        flog(logfile, "QSSR: independent layout check: %s\n", reconstruct(target, b, false));
    previous = valid && !why;
    // Keep the frame check armed after a terminal failure. A new
    // unverified frame must not use a late HDR vector field.
    if (active)
    {
        ++calls;
        // Menus and auxiliary views may omit the scene for many frames.
        // They do not represent a failed reconstruction of the world.
        misses = why && !gameMask && !target.extra && !g_vr_paused ? misses + 1 : 0;
        // Brief layout changes occur during menus and loading. A terminal
        // failure or sustained loss of the renderer ends VR for this launch.
        if (stopped || misses >= 60)
        {
            stopped = true;
            __atomic_store_n(&ready, false, __ATOMIC_RELEASE);
            vr_disable_output(why ? why : "QSSR stopped");
        }
    }
    if (active && (calls == 1 || calls % 900 == 0 || misses == 60 || (why && stopped && misses == 1)))
    {
        const auto *out = target.uav;
        if (why)
            flog(logfile, "QSSR: view check cb=%d uav=%08x %08x %08x %08x %08x %08x srv=%08x %08x %08x %08x\n",
                 target.cb != nullptr, out[0], out[1], out[2], out[3], out[4], out[5], target.srv[0], target.srv[1],
                 target.srv[2], target.srv[3]);
        flog(logfile, "QSSR: apply %llu, accepted %llu, %s, input formats %x/%x/%x, output %ux%u format %x, extra %d\n",
             (unsigned long long)calls, (unsigned long long)accepted, why ? why :
             target.masks ? "native after masks" : target.needsHistory && !target.copy ? "native after TAA" : "native",
             (g_mv_words[0][1] >> 20) & 511, (g_mv_words[1][1] >> 20) & 511, (g_mv_words[2][1] >> 20) & 511,
             ((out[1] >> 30) | ((out[2] & 0x3fff) << 2)) + 1, ((out[2] >> 14) & 0x3fff) + 1, (out[1] >> 20) & 511,
             int(target.extra));
    }
    return result;
}
} // namespace vq
