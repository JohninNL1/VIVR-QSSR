// SPDX-License-Identifier: GPL-3.0-or-later
// Native Mfsr2b ABI adapted from PS5_Vulkan runtime/qssr (MIT,
// Copyright (C) 2026 Mihawk) and Longshot's qssr_stream (GPL-3.0-or-later).
// The owner supplies the exact same staged module as Longshot. No RADV,
// vkQueueWaitIdle, independent submit or second reconstruction of the display copy.
#include "qssr_spv.h"
#include "qssr_packets.h"
#include "hash.hpp"

extern "C" int sceKernelLoadStartModule(const char *, size_t, const void *, uint32_t, const void *, int *);
extern "C" int32_t sceKernelReleaseDirectMemory(int64_t, size_t);

namespace vq
{
constexpr const char *path = VIVR_DIR "libScePsmlMfsr2b.prx";
constexpr const char *logfile = VIVR_DIR "ps5-worker.txt";
constexpr unsigned iw = 1280, ih = 720, ow = 1920, oh = 1080;
constexpr unsigned pixels = iw * ih, planes = pixels * 16 + ow * oh * 8;
constexpr unsigned block = 0x40000, stride = block + 0x10000;
constexpr unsigned workspace = planes + 256; // include the GPU proof records
static_assert(planes % 256 == 0 && CMD_RING == 8);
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
static_assert(sizeof(Parameters) == 128 && offsetof(Parameters, reset) == 0x64);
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
    Pass pass[2];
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
static bool verified()
{
    // SHA-256 of the owner's loader-ready Longshot test module, 2026-12-30.
    constexpr uint8_t expected[] = {0x1d, 0xbc, 0xd6, 0x9a, 0x92, 0xd6, 0x04, 0xa6, 0x32, 0xd6, 0xf0,
                                    0xcf, 0xa0, 0x5f, 0x00, 0xb6, 0xe8, 0x0f, 0xf9, 0x28, 0x88, 0x1e,
                                    0xfa, 0x02, 0x55, 0x60, 0xee, 0x02, 0xf7, 0x04, 0xd0, 0x6c};
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return false;
    std::vector<uint8_t> bytes(930266);
    size_t off = 0;
    while (off < bytes.size())
    {
        const auto n = read(fd, bytes.data() + off, bytes.size() - off);
        if (n <= 0)
            break;
        off += n;
    }
    uint8_t extra;
    const bool exact = off == bytes.size() && read(fd, &extra, 1) == 0;
    close(fd);
    return exact && !memcmp(ps5::crypto::sha256(bytes).data(), expected, sizeof(expected));
}

static bool makePipeline(VkDevice dev, VkBuffer storage)
{
    const VkDescriptorType tex = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, image = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                           buf = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, sampled = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    VkDescriptorSetLayoutBinding bindings[6] = {};
    for (unsigned i = 0; i < 6; ++i)
        bindings[i] = {i,
                       i < 3    ? tex
                       : i == 3 ? image
                       : i == 4 ? sampled
                                : buf,
                       1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo di{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    di.bindingCount = 6;
    di.pBindings = bindings;
    VkDescriptorSetLayout dsl{};
    if (vkCreateDescriptorSetLayout(dev, &di, nullptr, &dsl))
        return false;
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT, 0, 8};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount = li.pushConstantRangeCount = 1;
    li.pSetLayouts = &dsl;
    li.pPushConstantRanges = &range;
    if (vkCreatePipelineLayout(dev, &li, nullptr, &layout))
        return false;
    VkDescriptorPoolSize sizes[] = {{tex, 3}, {image, 1}, {sampled, 1}, {buf, 1}};
    VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pi.maxSets = 1;
    pi.poolSizeCount = 4;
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
    w.image(image, g_fg_dil);
    w.image(sampled, g_fg_lvl[0][0], g_fg_sampler);
    w.buffer(storage, workspace);
    w.commit(dev);
    VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    si.codeSize = sizeof(g_qssr_spv);
    si.pCode = g_qssr_spv;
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
    VkCommandBuffer cmd[CMD_RING * 2]{};
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = g_pool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = CMD_RING * 2;
    if (vkAllocateCommandBuffers(dev, &ai, cmd))
        return false;
    VkImageView views[]{g_mv_views[0], g_mv_views[1], g_mv_views[2], g_fg_dil, g_fg_lvl[0][0]};
    uint32_t tags[5][8]{};
    for (unsigned i = 0; i < 5; ++i)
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
        const uint32_t pc[] = {phase, index};
        vkCmdPushConstants(c, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), pc);
        vkCmdDispatch(c, phase ? 480 : iw / 8, phase ? 270 : ih / 8, 1);
        Table t{};
        if (ps5vk_debug_descriptor_tables(dev, &t, 1) != 1 || !t.words || t.set || t.bytes > 4096 ||
            t.low != uint32_t(uintptr_t(t.words)) || vkEndCommandBuffer(c))
            return false;
        for (unsigned i = 0; i < 5; ++i)
        {
            for (size_t j = 0; j + 8 <= t.bytes / 4; ++j)
                if (!memcmp(t.words + j, tags[i], 32))
                {
                    if (pass.binding[i])
                        return false;
                    pass.binding[i] = const_cast<uint32_t *>(t.words + j);
                }
            if (!pass.binding[i])
                return false;
        }
        describe(pass.binding[4], pixels * 16, ow, oh, 0x47, 0xfac);
        ps5vk_flush_cpu_cache(pass.binding[4], 32);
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
    for (unsigned i = 0; ok && i < CMD_RING * 2; ++i)
        ok = build(cmd[i], i / 2, i % 2);
    for (auto v : views)
        ps5vk_ps5_set_raw_view(v, nullptr);
    return ok;
}

// After the eyes, before Hmd2. The context and planes live for the game,
// as do MOTION's buffers. Roll back direct memory if setup fails.
static const char *start(VmaAllocator allocator)
{
    if (!g_vr_eye || !g_fg_ready || !g_fgc_ok || !g_cmd_ring_ok || !vr_hmd_present())
        return "missing headset, MOTION or command ring";
    if (!verified())
        return "missing or different Longshot module";
    int status = 0;
    const int handle = sceKernelLoadStartModule(path, 0, nullptr, 0, nullptr, &status);
    vr_module_info info{};
    info.size = sizeof(info);
    if (handle < 0 || sceKernelGetModuleInfo(handle, &info) || !info.nseg || !info.seg[0].addr ||
        info.seg[0].size < 0x150)
    {
        flog(logfile, "QSSR: module handle %#x status %#x\n", handle, status);
        return "load or module info failed";
    }
    const uintptr_t base = info.seg[0].addr;
    using Init = int32_t (*)();
    using ContextOp = int32_t (*)(void *, const void *, const void *, const void *);
    using Release = int32_t (*)(void *);
    const auto init = reinterpret_cast<Init>(base + 0xd0);
    const auto requirements = reinterpret_cast<ContextOp>(base + 0x110);
    const auto create = reinterpret_cast<ContextOp>(base + 0x120);
    const auto release = reinterpret_cast<Release>(base + 0x130);
    dispatch = reinterpret_cast<Dispatch>(base + 0x140);
    alignas(64) uint64_t args[8]{}, req[3]{};
    args[5] = ow | (oh << 16);
    int rc = init();
    if (!rc)
        rc = requirements(req, args, nullptr, nullptr);
    flog(logfile, "QSSR: init/requirements %#x, context %llu bytes, alignment %llu\n", rc, (unsigned long long)req[0],
         (unsigned long long)req[1]);
    if (rc || !req[0] || req[0] > (64u << 20) || !req[1] || (req[1] & (req[1] - 1)))
        return "unsupported context";
    if (vr_log_free_dmem("before QSSR") < VR_HMD2_RESERVE + req[0] + workspace + 65536 + CMD_RING * stride)
        return "keeping Hmd2 memory free";
    int64_t phys = -1;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), req[0], req[1], 12, &phys) || phys < 0)
        return "context allocation";
    alignas(64) uint64_t record[] = {uint64_t(phys), req[0]};
    args[2] = uintptr_t(record);
    args[3] = 1;
    rc = create(&context, args, nullptr, nullptr);
    if (rc || !context)
    {
        sceKernelReleaseDirectMemory(phys, req[0]);
        return "createContext";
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
    if (vmaCreateBuffer(allocator, &bi, &aci, &storage, &alloc, &map) == VK_SUCCESS && map.pMappedData &&
        !(uintptr_t(map.pMappedData) & 255) && !(uintptr_t(map.pMappedData) >> 48) &&
        makePipeline(g_vkdevice, storage) && vr_log_free_dmem("after QSSR") >= VR_HMD2_RESERVE)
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
    __atomic_store_n(&ready, !reason, __ATOMIC_RELEASE);
    flog(logfile, "QSSR: %s (%s)\n", !reason ? "ready" : "using game TAA",
         reason ? reason : "native scene 1280x720 to 1920x1080, 4K scene target");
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

struct Target
{
    dcbp_head *cb;
    dcbp_head before;
    uint32_t uav[8], srv[8];
    bool extra;
};
static bool capture(Target &t, uint64_t self)
{
    t.cb = renderHead();
    if (!t.cb)
        return false;
    t.before = *t.cb;
    const auto resource = field(mv_ld(self, 0x58), 8), uav = mv_ld(self, 0x60);
    t.extra = *(const uint8_t *)(self + 0x98) == 1;
    if (!resource || field(uav, 8) != resource || !view(uav, t.uav) || !view(field(resource, 0x28), t.srv))
        return false;
    if (t.extra)
    {
        const auto alt = mv_ld(self, 0x88);
        const auto src = alt ? field(alt, 8) : field(mv_ld(self, 0x68), 8);
        if (src && src != resource)
            return false;
    }
    return surfaces(g_mv_words, t.uav, t.srv);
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

static uint64_t calls, accepted, completed, lastCut, lastTime;
static bool previous, stopped;
static uint32_t busy;
static const char *reconstruct(const Target &t, uint64_t self)
{
    auto &cb = *t.cb;
    const auto begin = uintptr_t(t.before.up), end = uintptr_t(cb.up), limit = uintptr_t(cb.down);
    if (cb.bottom != t.before.bottom || cb.top != t.before.top || begin < uintptr_t(cb.bottom) || begin >= end ||
        end - begin > 0x10000 || limit <= end || limit > uintptr_t(cb.top) || ((begin | end | limit) & 3) ||
        !mapped(begin, end - begin, 3))
        return "apply crossed a segment or command span unavailable";
    const unsigned n = unsigned((end - begin) / 4);
    Plan r;
    if (!plan(t.before.up, n, t.extra, r))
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
                    at += snprintf(text + at, sizeof(text) - at, " %02x", code);
                i += k;
            }
            flog(logfile, "QSSR: apply layout %u words, first packets (%u grids seen):%s\n", n, passes, text);
        }
        return "unrecognized apply dispatches";
    }
    const unsigned index = unsigned(accepted % CMD_RING);
    Slot &s = slots[index];
    uint32_t *cmd = slotData(index);
    uint64_t *sync = reinterpret_cast<uint64_t *>(cmd + block / 4);
    uint32_t *proof = reinterpret_cast<uint32_t *>(memory + planes) + 4 * index;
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
            return "conversion did not produce a finite scene sample";
        }
        ++completed;
        if (completed == 1 || completed % 900 == 0 || (g_vr_timing_on && completed % 30 == 0))
            flog(logfile, "QSSR: GPU completed %llu, linear %.4f %.4f %.4f, input %.3f module %.3f output %.3f ms\n",
                 (unsigned long long)completed, double(rgb[0]), double(rgb[1]), double(rgb[2]),
                 double(sync[2] - sync[1]) * 1e-5, double(sync[3] - sync[2]) * 1e-5, double(sync[4] - sync[3]) * 1e-5);
        s.busy = false;
    }

    alignas(64) uint32_t desc[4][16]{};
    describe(desc[0], pixels * 16, ow, oh, 0x47, 0xfac);
    describe(desc[1], 0, iw, ih, 0x47, 0xfac);
    describe(desc[2], pixels * 8, iw, ih, 0x1d, 0x22c);
    describe(desc[3], pixels * 12, iw, ih, 0x16, 0x204);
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
    p.sharpness = .5f;
    const uint64_t now = sceKernelGetProcessTime();
    p.reset = !previous || g_mv_cuts != lastCut || now - lastTime > 200000;
    memset(cmd, 0, block + 64);
    memset(proof, 0, 16);
    ps5vk_flush_cpu_cache(proof, 16);
    Commands c{cmd, cmd + block / 4, cmd, cmd + block / 4};
    const int rc = dispatch(context, &c, &p);
    if (rc || uintptr_t(c.up) < uintptr_t(cmd) || uintptr_t(c.up) > uintptr_t(cmd) + block || (uintptr_t(c.up) & 3))
    {
        flog(logfile, "QSSR: dispatch rc %#x\n", rc);
        stopped = true;
        return "dispatch failed";
    }
    const unsigned count = unsigned((uintptr_t(c.up) - uintptr_t(cmd)) / 4);
    unsigned words, dispatches;
    if (!inspect(cmd, count, p.reset, words, dispatches) || words > 8192)
    {
        stopped = true;
        return "unexpected module packets";
    }
    for (auto &pass : s.pass)
    {
        for (unsigned i = 0; i < 4; ++i)
        {
            memcpy(pass.binding[i], i == 3 ? t.uav : g_mv_words[i], 32);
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
    barrier(w, uintptr_t(sync), 4);

    const unsigned length = unsigned(w - work), need = length + r.restore + r.tail;
    if (need > 0x3ffe || limit - end < (need + 128u) * 4 || !mapped(end, (need + 1u) * 4, 3))
        return "not enough contiguous space";
    // No original packet is changed until AGC has reserved the complete
    // extension in this same segment. A declined reservation stays a NOP.
    uint32_t *ext = sceAgcCbNop(t.cb, need);
    if (ext != reinterpret_cast<uint32_t *>(end) || cb.bottom != t.before.bottom ||
        (cb.up != ext + need && cb.up != ext + need + 1) ||
        !replace(t.before.up, n, t.extra, work, length, ext, unsigned(cb.up - ext)))
        return "non-contiguous reservation";
    s.busy = true;
    lastTime = now;
    lastCut = g_mv_cuts;
    ++accepted;
    if (accepted == 1 || accepted % 900 == 0)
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
    if (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE) || __atomic_exchange_n(&busy, 1u, __ATOMIC_ACQUIRE))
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
    const char *why = valid ? reconstruct(target, b) : "texture contract or command buffer unavailable";
    previous = valid && !why;
    if (active && (++calls == 1 || calls % 900 == 0 || (why && stopped)))
    {
        const auto *out = target.uav;
        flog(logfile, "QSSR: apply %llu, accepted %llu, %s, input formats %x/%x/%x, output %ux%u format %x, extra %d\n",
             (unsigned long long)calls, (unsigned long long)accepted, why ? why : "native",
             (g_mv_words[0][1] >> 20) & 511, (g_mv_words[1][1] >> 20) & 511, (g_mv_words[2][1] >> 20) & 511,
             ((out[1] >> 30) | ((out[2] & 0x3fff) << 2)) + 1, ((out[2] >> 14) & 0x3fff) + 1, (out[1] >> 20) & 511,
             int(target.extra));
    }
    __atomic_store_n(&busy, 0u, __ATOMIC_RELEASE);
    return result;
}
} // namespace vq
