// Optional arguments are the unmodified PS5_QSSRProbe command captures.
#include "../qssr_profile.h"
#include "../../one/vi_build.h"
#include "../qssr_packets.h"
#include <cassert>
#include <cstdio>
#include <vector>
#if defined(__x86_64__) && defined(__AVX2__)
#include "../../vivr_dir.h"
#include "../menu_draw.h"
static void check_menu()
{
    md_state s{};
    s.base_profile = true;
    s.v[IT_VRQWORK] = VR_WORK_INPUT;
    s.v[IT_VRQINPUT] = VR_INPUT_HYBRID;
    for (int i = 0; i < 3; ++i)
    {
        md_qssr_apply(s.v, i);
        assert(md_qssr_preset(s.v) == i && s.v[IT_VRQRENDER] == i + 1);
        assert(s.v[IT_VRQWORK] == VR_WORK_INPUT && s.v[IT_VRQINPUT] == VR_INPUT_HYBRID);
        assert(s.v[IT_VRPROFILE] == (i == 2 ? VR_QSSR_60 : VR_QSSR_40));
        md_build_pages(s);
        assert(md_row_of(11, IT_VRQPRESET) >= 0);
        assert(md_row_of(MD_QSSR_PAGE, IT_VR40FG) >= 0 && md_row_of(MD_QSSR_PAGE, IT_VRQMASK) == 7);
        assert(md_row_of(MD_QPICTURE_PAGE, IT_VRQHISTORY) == 7);
        assert(!strcmp(MD_IT[IT_VRQINPUT].vals[VR_INPUT_HYBRID], "HYBRID"));
        s.v[IT_VRQQUALITY] = 0;
        md_build_pages(s);
        assert(md_qssr_preset(s.v) == 3 && md_row_of(MD_QSSR_PAGE, IT_VRQWORK) == -1);
    }
    s.pro = true;
    md_build_pages(s);
    assert(md_row_of(11, IT_VRQPRESET) == -1 && g_md_rcount[MD_QSSR_PAGE] == 0);
}
#endif

static void check_stream(const std::vector<uint32_t> &data)
{
    unsigned words, dispatches;
    const bool reset = (data.at(40) & 1) != 0;
    const auto count = unsigned(data.size());
    assert(vq::inspect(data.data(), count, reset, words, dispatches));
    assert(!vq::inspect(data.data(), count, !reset, words, dispatches));
    assert(vq::inspect(data.data(), count, reset, words, dispatches));
    printf("accepted %u module words, %u command words, %u dispatches, reset %d\n", count, words, dispatches, reset);
    std::vector<uint32_t> work(words);
    assert(vq::copyPackets(work.data(), data.data(), count, false) == words);
    // Render pass, main resolve, inline data, optional post pass. The
    // displaced commands must still reference the original inline data.
    for (auto scene : {vr_scene_for(VR_QSSR_60, 0, 1440), vr_scene_for(VR_QSSR_40, 720, 1080),
                       vr_scene_for(VR_QSSR_40, 720, 1440), vr_scene_for(VR_QSSR_40, 900, 1440),
                       vr_scene_for(VR_QSSR_60, 900, 1080), vr_scene_for(VR_QSSR_40, 720, 2160)})
        for (bool extra : {false, true})
        {
            std::vector<uint32_t> game{0xc0017600, 0x207,  8,          0xc0031500, 160, 90,         1,          1,
                                       0xc0036300, 0x1234, 2,          0x80000000, 4,   0xc0031500, 480,        270,
                                       1,          1,      0xc0021000, 123,        456, 789,        0xc0004600, 0x407};
            const auto [iw, ih, ow, oh] = scene;
            game[14] = ow / 8;
            game[15] = oh / 8;
            game[4] = (iw + 7) / 8;
            game[5] = (ih + 7) / 8;
            if (extra)
                game.insert(game.end(), {0xc0017600, 0x20c, 1024, 0xc0031500, ow / 8, oh / 8, 1, 1});
            const unsigned n = unsigned(game.size());
            vq::Plan plan;
            assert(!vq::plan(game.data(), n, !extra, plan, iw, ih, ow, oh));
            assert(vq::plan(game.data(), n, extra, plan, iw, ih, ow, oh));
            assert(plan.at == 13 && plan.restore == 8 && plan.tail == (extra ? 10 : 2));
            unsigned need = words + plan.restore + plan.tail;
            auto b = game;
            b.resize(n + need + 1);
            auto replace = [&](unsigned room)
            { return vq::replace(b.data(), n, extra, work.data(), words, b.data() + n, room, iw, ih, ow, oh); };
            assert(!replace(need - 1) && !memcmp(b.data(), game.data(), n * 4));
            for (auto bad : {0xc0033f00u, 0xc0031501u, 0xc0032200u, 0xc1001500u})
            {
                b[13] = bad;
                auto before = b;
                assert(!replace(need) && b == before);
            }
            b[13] = game[13];
            b[14] = ow / 8 + 1;
            assert(!replace(need));
            b[14] = ow / 8;
            assert(replace(need + 1));
            assert(vq::op(b[13]) == 0x10 && vq::length(b[13]) == n - 13);
            assert(!memcmp(b.data(), game.data(), 13 * 4));
            assert(!memcmp(b.data() + 14, game.data() + 14, (n - 14) * 4));
            assert(!memcmp(b.data() + n, work.data(), words * 4));
            assert(!memcmp(b.data() + n + words, game.data(), 3 * 4));
            assert(!memcmp(b.data() + n + words + 3, game.data() + 8, 5 * 4));
            assert(!memcmp(b.data() + n + words + 8, game.data() + 22, plan.tail * 4));
            assert(b.back() == 0xffff1000u);
        }
    unsigned copied = 0;
    for (unsigned i = 0; i < count;)
    {
        const unsigned n = vq::length(data[i]);
        if (((data[i] >> 8) & 255) != 0x10)
        {
            assert(!memcmp(work.data() + copied, data.data() + i, n * 4));
            copied += n;
        }
        i += n;
    }
    assert(copied == words);
}

// Use the checked-in identification windows only, without any game binary.
static int window_reader(int build, uintptr_t va, void *out, size_t count)
{
    assert(count == 16);
    for (const auto &release : vi_releases)
        for (const auto &w : release.signatures)
            if (va == 0x400000 + w.rva)
            {
                if (build < 0)
                    return -1;
                if (build == 0)
                    memset(out, 0, count);
                else if (build == release.build || build == 4)
                    memcpy(out, w.bytes, count);
                else
                    memset(out, 0x99, count);
                return 0;
            }
    return -1;
}

int main(int argc, char **argv)
{
#if defined(__x86_64__) && defined(__AVX2__)
    check_menu();
#endif
    for (const char *id : {"PPSA01547", "PPSA38500"})
    {
        char record[64]{};
        memcpy(record + 17, id, 9);
        assert(!strcmp(vi_title(record, sizeof(record)), id));
        assert(!strcmp(vi_title(id, 9), id));
        for (auto v : {VI_002, VI_003})
        {
            assert(vi_identify(v, 0x400000, window_reader) == v);
            assert(vi_version(vi_build_name(v)) == v);
            assert(vi_has_vr_profile(v) == (v == VI_002));
        }
    }
    assert(!vi_title("PPSA385000", 10) && !vi_title("PPSA29660", 9));
    assert(!vi_title("PPSA0154", 8));
    assert(!vi_version("01.003.002") && !vi_has_vr_profile(VI_UNKNOWN));
    assert(!vi_identify(0, 0x400000, window_reader));
    assert(!vi_identify(-1, 0x400000, window_reader));
    assert(vi_identify(3, 0x400000, window_reader) == -1);
    assert(vi_identify(4, 0x400000, window_reader) == -1);
    assert(vr_model(0) == VR_MODEL_UNKNOWN && vr_model(1LL << 40) == VR_MODEL_UNKNOWN);
    assert(vr_model(12438LL << 20) == VR_MODEL_BASE);
    assert(vr_model(13056LL << 20) == VR_MODEL_PRO);
    assert(vr_model(13654LL << 20) == VR_MODEL_PRO);
    for (int module : {0, 1})
    {
        assert(vr_renderer(VR_MODEL_UNKNOWN, module) == VR_ROUTE_2D);
        assert(vr_renderer(VR_MODEL_BASE, module) == (module ? VR_ROUTE_QSSR : VR_ROUTE_2D));
        assert(vr_renderer(VR_MODEL_PRO, module) == VR_ROUTE_PSSR);
    }
    for (int mode = -1; mode <= VR_PROFILE_COUNT; ++mode)
    {
        assert(!vr_profile_matches_model(VR_MODEL_UNKNOWN, mode));
        assert(vr_profile_matches_model(VR_MODEL_PRO, mode) == (mode == VR_STOCK));
        assert(vr_profile_matches_model(VR_MODEL_BASE, mode) == (mode == VR_QSSR_60 || mode == VR_QSSR_40));
    }
    assert(vr_pro_scale(0) == 45 && vr_pro_scale(50) == 52 && vr_pro_scale(720) == 45);
    for (int p : {35, 40, 45, 52, 60})
        assert(vr_pro_scale(p) == p);
    assert(vr_profile_supported(0x13600007, 12438LL << 20));
    assert(vr_profile_supported(0x13600007, 13654LL << 20));
    assert(!vr_profile_supported(0x13600000, 0));
    assert(vr_profile_can_arm(0x13600007, 0));
    assert(vr_profile_can_arm(0x13600007, 12438LL << 20));
    assert(vr_profile_can_arm(0x13600007, 13654LL << 20));
    assert(!vr_profile_can_arm(0x13600007, -1));
    assert(!vr_profile_can_arm(0x13600007, 1024LL << 20));
    assert(!vr_profile_can_arm(0x13400000, 0));
    assert(!vr_profile_supported(0x13400000, 12438LL << 20));
    for (int i = -1; i < 5; ++i)
    {
        assert(!vr_profile_select(0, 1, i) && !vr_profile_select(1, 0, i));
        assert(vr_profile_select(1, 1, i) == (i == VR_QSSR_40 ? VR_QSSR_40 : VR_QSSR_60));
    }
    assert(VR_QSSR_60 == 2 && VR_QSSR_40 == 3);
    const int initial = vr_profile_select(1, 1, VR_PROFILE_DEFAULT);
    assert(initial == VR_QSSR_40 && vr_profile_fps(initial) == 40);
    assert(vr_gen_for(initial, VR_GEN_DEFAULT) == VR_GEN_BLEND);
    assert(vr_profile_select(1, 1, VR_STOCK) == VR_QSSR_60);
    assert(vr_gen_for(initial, VR_GEN_OFF) == VR_GEN_OFF);
    assert(vr_profile_select(1, 0, VR_PROFILE_DEFAULT) == VR_STOCK);
    const auto fresh = vr_scene_for(initial, 0, 1440);
    assert(vr_qssr_2x(initial, fresh));
    assert(!vr_qssr_2x(VR_STOCK, fresh) && !vr_qssr_2x(VR_60, fresh));
    assert(vr_qssr_2x(VR_QSSR_60, vr_scene_for(VR_QSSR_60, 720, 1440)));
    assert(!vr_qssr_2x(VR_QSSR_60, vr_scene_for(VR_QSSR_60, 0, 1440)));
    assert(!vr_qssr_2x(initial, vr_scene_for(initial, 720, 1080)));
    assert(!vr_qssr_2x(initial, vr_scene_for(initial, 720, 2160)));
    assert(!vr_qssr_2x(initial, vr_scene_for(initial, 900, 1440)));
    assert(vq::options(false, false, 0) == 0 && vq::options(true, true, .15f) == 11);
    assert(vq::options(true, false, 0) == 1 && vq::options(false, true, 0) == 2);
    assert(vq::options(false, false, .25f) == 8);
    for (unsigned requested : {0u, 1u, 2u, 3u, 8u, 9u, 10u, 11u})
    {
        unsigned attempt = 0, flags = vq::effectSubset(requested, attempt);
        assert(flags == requested);
        while (flags & 10u)
        {
            unsigned next = vq::effectSubset(requested, ++attempt);
            assert(next < flags && !(next & ~requested) && (next & 1u) == (requested & 1u));
            assert(attempt <= 3);
            flags = next;
        }
    }
    for (float j : {-.5f, -.324f, 0.f, .117f, .5f})
    {
        assert(vq::dispatchJitter(j, false) == j);
        assert(-2.f * vq::dispatchJitter(j, true) == 2.f * j);
        assert(2.f * vq::dispatchJitter(j, true) == -2.f * j);
    }
    assert(fresh.iw == 1280 && fresh.ih == 720 && fresh.ow == 2560 && fresh.oh == 1440);
    for (int mode : {VR_QSSR_60, VR_QSSR_40})
    {
        const auto uhd = vr_scene_for(mode, 720, 2160);
        assert(vr_qssr_4k(uhd) && vr_qssr_4k(vr_scene_for(mode, 0, 2160)));
        assert(uhd.iw == 1280 && uhd.ih == 720 && uhd.ow == 3840 && uhd.oh == 2160);
        assert(vr_qssr_reserve_heap(mode, uhd));
        assert(vr_qssr_context_ok(uhd, 0xa290000, 65536));
        assert(!vr_qssr_context_ok(uhd, 0xa2a0000, 65536));
        assert(!vr_qssr_context_ok(uhd, 0xa290000, 4096));
        assert(!vr_qssr_context_ok(uhd, 0x4b90000, 65536));
        for (auto v : {900u, 1116u})
            assert(vr_scene_for(mode, v, 2160).oh == 1440);
        for (int path : {VR_FG_4K, VR_FG_1440, VR_FG_DIRECT})
        {
            assert(vr_fg_path(mode, uhd, path, 1) == path);
            assert(vr_fg_path(mode, uhd, path, 0) == VR_FG_4K);
        }
    }
    assert(!vr_qssr_4k(vr_scene_for(VR_STOCK, 720, 2160)));
    assert(!vr_qssr_4k(vr_scene_for(VR_60, 720, 2160)));
    assert(vr_qssr_context_ok(fresh, 0x4b90000, 65536));
    assert(!vr_qssr_context_ok(fresh, VR_QSSR_4K_BYTES, 65536));
    assert(!vr_qssr_context_ok(fresh, 0, 65536));
    assert(!vr_qssr_context_ok(fresh, 0x4b90000, 123));
    assert(vr_qssr_reserve_heap(VR_QSSR_40, fresh));
    assert(!vr_qssr_reserve_heap(VR_QSSR_60, fresh));
    for (int row = 0; row < 4; ++row)
    {
        assert(vr_input_for_target(row, VR_TARGET_4K) == (row == 0 ? 0 : 1));
        assert(vr_target_for_input(row, VR_TARGET_4K) == (row <= 1 ? VR_TARGET_4K : VR_TARGET_1440));
        assert(vr_input_for_target(row, VR_TARGET_1080) == (row == 3 ? 2 : row));
        assert(vr_target_for_input(row, VR_TARGET_1080) == (row == 3 ? VR_TARGET_1440 : VR_TARGET_1080));
    }
    const auto doubled = vr_scene_for(VR_QSSR_40, 0, 1440);
    assert(doubled.iw == 1280 && doubled.ih == 720 && doubled.ow == 2560 && doubled.oh == 1440);
    assert(vr_scene_for(VR_QSSR_40, 720, 1080).oh == 1080);
    assert(vr_scene_for(VR_QSSR_60, 0, 1440).ih == 1116);
    for (int path : {VR_FG_4K, VR_FG_1440, VR_FG_DIRECT})
    {
        assert(vr_fg_path(VR_QSSR_40, doubled, path, 1) == path);
        assert(vr_fg_path(VR_QSSR_40, doubled, path, 0) == VR_FG_4K);
        assert(vr_fg_path(VR_QSSR_60, doubled, path, 1) == path);
        for (unsigned opt : {720u, 900u})
            assert(vr_fg_path(VR_QSSR_40, vr_scene_for(VR_QSSR_40, opt, 1080), path, 1) == VR_FG_4K);
        assert(vr_fg_block(path, 1, 1, 1280, 720, doubled) == path);
        assert(vr_fg_block(path, 0, 1, 1280, 720, doubled) == VR_FG_4K);
        assert(vr_fg_block(path, 1, 0, 1280, 720, doubled) == VR_FG_4K);
        assert(vr_fg_block(path, 1, 1, 1600, 900, doubled) == VR_FG_4K);
        assert(vr_fg_resolves(path, 2) == (path == VR_FG_DIRECT ? 0u : 2u));
    }
    assert(vr_fg_path(VR_QSSR_40, doubled, 9, 1) == VR_FG_4K);
    const auto high = vr_scene_for(VR_QSSR_40, 900, 1440);
    for (auto scene : {fresh, high, vr_scene_for(VR_QSSR_60, 1116, 1440), vr_scene_for(initial, 720, 2160)})
    {
        assert(vr_qssr_picture(initial, scene) && !vr_qssr_picture(VR_STOCK, scene));
        unsigned w, h;
        assert(!vr_qssr_work(scene, VR_WORK_FULL, &w, &h) && w == scene.ow && h == scene.oh);
        assert(!vr_qssr_work(scene, 42, &w, &h));
        assert(vr_qssr_work(scene, VR_WORK_INPUT, &w, &h));
        assert(w == scene.iw && h >= scene.ih && !(h % 8) && h - scene.ih < 8);
        assert(vr_qssr_work(scene, VR_WORK_1080, &w, &h));
        assert(w >= 1920 && h >= 1080 && w >= scene.iw && h >= scene.ih);
        for (int path : {VR_FG_DIRECT, VR_FG_1440})
        {
            assert(vr_fg_path(initial, scene, path, 1) == path);
            assert(vr_fg_path(initial, scene, path, 0) == VR_FG_4K);
            assert(vr_fg_block(path, 1, 1, scene.iw, scene.ih, scene) == path);
            assert(vr_fg_block(path, 1, 1, scene.iw, scene.ih - 1, scene) == VR_FG_4K);
        }
    }
    assert(!strcmp(vr_qssr_scene_id(high), "res-qssr-900"));
    assert(!vr_qssr_picture(initial, vr_scene_for(initial, 900, 1080)));
    assert(!vr_qssr_scene_id({1600, 720, 2560, 1440}));
    assert(vr_qssr_compact_ok(46923776, 65536, 1, VR_QSSR_4K_BYTES));
    assert(!vr_qssr_compact_ok(46923776, 4096, 1, VR_QSSR_4K_BYTES));
    assert(!vr_qssr_compact_ok(46923776, 65536, 2, VR_QSSR_4K_BYTES));
    for (auto n : {0ull, 46923777ull, VR_QSSR_4K_BYTES, VR_QSSR_4K_BYTES + 65536})
        assert(!vr_qssr_compact_ok(n, 65536, 1, VR_QSSR_4K_BYTES));
    assert(vq::planeBytes(1600 * 900, true, true) == 5760000);
    assert(vq::planeBytes(1600 * 900, false, false) == 23040000);
    assert(vq::planeBytes(1600 * 900, true, false) == 0);
    for (unsigned flags = 0; flags < 16; ++flags)
        assert(vq::stockMask(flags & 1, flags & 2, flags & 4, flags & 8) == (flags == 7));
    assert(high.iw == 1600 && high.ih == 900 && high.ow == 2560 && high.oh == 1440);
    assert((high.ih + 7) / 8 == 113 && high.iw * high.ih % 64 == 0);
    assert(vr_scene_for(VR_QSSR_40, 1080, 1080).ih == 720);
    for (int mode : {VR_QSSR_40, VR_QSSR_60})
    {
        for (unsigned h : {720u, 900u, 1116u})
            for (unsigned target : {1080u, 1440u})
            {
                auto scene = vr_scene_for(mode, h, target);
                assert(scene.ih == h && scene.oh == (h == 1116 ? 1440 : target));
                assert(scene.iw * 9 == scene.ih * 16 && scene.ow * 9 == scene.oh * 16);
                assert(scene.iw * scene.ih % 64 == 0 && scene.iw < scene.ow);
            }
    }
    assert(vr_scene_for(VR_QSSR_60, 0, 1080).ih == 900);
    assert(vr_scene_for(VR_60, 720, 1080).ih == 1116);
    assert(vr_gen_for(VR_QSSR_40, 42) == VR_GEN_BLEND);
    assert(vr_profile_confirm(VR_QSSR_40, 0, 1) == VR_QSSR_60);
    assert(vr_profile_confirm(VR_QSSR_40, 1, 0) == VR_QSSR_60);
    assert(vr_profile_confirm(VR_QSSR_40, 1, 1) == VR_QSSR_40);
    for (int mode : {VR_60, VR_QSSR_60, VR_QSSR_40})
    {
        const unsigned fps = vr_profile_fps(mode);
        assert(vr_profile_qssr(mode) == (mode != VR_60));
        assert(vr_profile_half_rate(mode) && !vr_profile_half_rate(VR_STOCK));
        assert(fps == (mode == VR_QSSR_40 ? 40u : 30u));
        for (int request : {VR_GEN_OFF, VR_GEN_BLEND, VR_GEN_WARP})
        {
            const int gen = vr_gen_for(mode, request);
            const unsigned rate = gen ? 60 : fps;
            unsigned made = 0, consumed = 0, interpolated = 0;
            for (unsigned b = 0; b < fps; ++b)
            {
                float t[3]{};
                unsigned n = vr_profile_times(mode, gen, b, t);
                assert(n >= 1 && n <= 2);
                for (unsigned j = 0; j < n; ++j)
                {
                    ++made;
                    assert(t[j] > 0 && t[j] <= 1);
                    const double error = (b + double(t[j])) / fps - double(made) / rate;
                    assert(error > -1e-8 && error < 1e-8);
                    interpolated += t[j] < 1.f;
                }
            }
            for (unsigned k = 1; k <= 60; ++k)
                consumed += !vr_profile_repeat(mode, gen, k);
            assert(consumed == rate && made == rate);
            assert(interpolated == (gen ? fps : 0));
        }
    }
    unsigned carry = 0;
    unsigned long long due = 0;
    for (unsigned k = 1; k <= 360000; k++)
    {
        due = vr_next_slot(due, due, &carry);
        assert(due == k * 1000000ull / 60);
    }
    assert(vr_next_slot(100, 80000, &carry) == 96666);
    vr_gaze_clock eye{};
    assert(!vr_gaze_fresh(&eye, 0, 100));
    assert(vr_gaze_fresh(&eye, 123, 100));
    assert(vr_gaze_fresh(&eye, 123, 50099));
    assert(!vr_gaze_fresh(&eye, 123, 50100));
    assert(vr_gaze_fresh(&eye, 124, 50101));
    uint32_t in[3][8]{}, uav[8]{}, srv[8]{};
    auto surface = [](uint32_t *p, unsigned w, unsigned h, unsigned fmt, unsigned addr)
    {
        p[0] = addr;
        p[1] = (fmt << 20) | ((w - 1) << 30);
        p[2] = 0x80000000 | ((w - 1) >> 2) | ((h - 1) << 14);
        p[3] = 0x91b00fac;
    };
    surface(in[0], 1280, 720, 0x1d, 1);
    surface(in[1], 1280, 720, 0x16, 2);
    surface(in[2], 1280, 720, 0x47, 3);
    surface(uav, 1920, 1080, 0x47, 4);
    memcpy(srv, uav, sizeof(srv));
    assert(vq::surfaces(in, uav, srv, 1280, 720, 1920, 1080));
    srv[0] = 5;
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 1920, 1080));
    srv[0] = uav[0] = 3;
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 1920, 1080));
    srv[0] = uav[0] = 4;
    surface(in[0], 1920, 1080, 0x1d, 1);
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 1920, 1080));
    surface(in[0], 1984, 1116, 0x1d, 1);
    surface(in[1], 1984, 1116, 0x16, 2);
    surface(in[2], 1984, 1116, 0x47, 3);
    surface(uav, 2560, 1440, 0x47, 4);
    memcpy(srv, uav, sizeof(srv));
    assert(vq::surfaces(in, uav, srv, 1984, 1116, 2560, 1440));
    uav[6] = 1;
    assert(!vq::surfaces(in, uav, srv, 1984, 1116, 2560, 1440));
    uav[6] = 0;
    assert(!vq::surfaces(in, uav, srv, 1984, 1116, 1984, 1116));
    surface(in[0], 1280, 720, 0x1d, 1);
    surface(in[1], 1280, 720, 0x16, 2);
    surface(in[2], 1280, 720, 0x47, 3);
    assert(vq::surfaces(in, uav, srv, 1280, 720, 2560, 1440));
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 1920, 1080));
    surface(uav, 3840, 2160, 0x47, 4);
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 3840, 2160)); // old SRV
    memcpy(srv, uav, sizeof(srv));
    assert(vq::surfaces(in, uav, srv, 1280, 720, 3840, 2160));
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 2560, 1440));
    surface(uav, 2560, 1440, 0x47, 4);
    memcpy(srv, uav, sizeof(srv));
    uint32_t hist[8]{};
    surface(hist, 2560, 1440, 0x47, 5);
    assert(vq::historyPair(in, uav, hist, hist, 1280, 720, 2560, 1440));
    assert(!vq::historyPair(in, uav, uav, uav, 1280, 720, 2560, 1440));
    assert(!vq::historyPair(in, uav, hist, uav, 1280, 720, 2560, 1440));
    // History and scene have different GPU tile modes in VI. Never
    // allow that exception for QSSR's main output or mismatched views.
    hist[3] = 0x90100fac;
    assert(!vq::surfaces(in, hist, hist, 1280, 720, 2560, 1440));
    assert(vq::historyPair(in, uav, hist, hist, 1280, 720, 2560, 1440));
    uint32_t other[8];
    memcpy(other, hist, sizeof(other));
    other[3] = 0x91b00fac;
    assert(!vq::historyPair(in, uav, hist, other, 1280, 720, 2560, 1440));
    other[3] = 0x90200fac;
    assert(!vq::historyPair(in, uav, other, other, 1280, 720, 2560, 1440));
    other[3] = hist[3];
    other[5] = 0x700000;
    assert(!vq::historyPair(in, uav, hist, other, 1280, 720, 2560, 1440));
    hist[0] = in[1][0];
    assert(!vq::historyPair(in, uav, hist, hist, 1280, 720, 2560, 1440));
    hist[0] = 5;
    hist[6] = 1;
    assert(!vq::historyPair(in, uav, hist, hist, 1280, 720, 2560, 1440));
    surface(in[0], 1600, 900, 0x1d, 1);
    surface(in[1], 1600, 900, 0x16, 2);
    surface(in[2], 1600, 900, 0x47, 3);
    assert(vq::surfaces(in, uav, srv, 1600, 900, 2560, 1440));
    assert(!vq::surfaces(in, uav, srv, 1984, 1116, 2560, 1440));
    hist[6] = 0;
    assert(vq::historyPair(in, uav, hist, hist, 1600, 900, 2560, 1440));
    assert(!vq::historyPair(in, uav, hist, hist, 1280, 720, 2560, 1440));
    assert(!vq::historyPair(in, uav, hist, hist, 1600, 900, 3840, 2160));
    // The setup order captured in the base PS5's 97-word apply.
    std::vector<uint32_t> span;
    auto packet = [&](unsigned op, unsigned k)
    {
        span.push_back(0xc0000000u | (op << 8) | ((k - 2) << 16));
        span.resize(span.size() + k - 1, 0);
    };
    packet(0x50, 7);
    for (unsigned i = 0; i < 2; ++i)
    {
        packet(0x49, 8);
        packet(0x79, 3);
        packet(0x3c, 7);
        packet(0x79, 3);
        packet(0x58, 8);
        packet(0x63, 5);
        packet(0x76, 6);
        span.insert(span.end(), {0xc0031500u, i ? 320u : 248u, i ? 180u : 140u, 1, 1});
    }
    vq::Plan native;
    assert(span.size() == 97 && vq::plan(span.data(), span.size(), false, native, 1984, 1116, 2560, 1440));
    assert(native.at == 92 && !native.tail && native.restore == 22);
    assert(!vq::plan(span.data(), span.size(), false, native, 1984, 1116, 1984, 1116));
    span[48] = 160;
    span[49] = 90;
    assert(!vq::plan(span.data(), span.size(), false, native, 1280, 720, 3840, 2160));
    span[93] = 480;
    span[94] = 270;
    assert(vq::plan(span.data(), span.size(), false, native, 1280, 720, 3840, 2160));
    assert(!vq::surfaces(in, uav, srv, 1280, 720, 1920, 1080));
    // DEV.7 720p capture has four-word event packets before each wait.
    // Validate the two protected paths using the same two-grid span.
    span.clear();
    packet(0x50, 7);
    for (unsigned i = 0; i < 2; ++i)
    {
        const unsigned start = span.size();
        packet(0x49, 8);
        span[start + 2] = 0x20000000;
        packet(0x79, 4);
        packet(0x3c, 7);
        span[start + 13] = 0x13;
        packet(0x79, 3);
        packet(0x58, 8);
        packet(0x63, 5);
        packet(0x76, i ? 4 : 6);
        span.insert(span.end(), {0xc0031500u, i ? 320u : 160u, i ? 180u : 90u, 1, 1});
    }
    const unsigned size = span.size();
    assert(vq::plan(span.data(), size, false, native, 1280, 720, 2560, 1440));
    assert(vq::canSkipPrep(span.data(), size, native));
    for (auto policy : {vq::StockWork::KeepBoth, vq::StockWork::SkipBoth})
    {
        auto game = span;
        game.resize(size + 32);
        const uint32_t work[] = {0xc0031500u, 160, 90, 1, 1};
        auto commit = [&] { return vq::replace(game.data(), size, false, work, 5, game.data()+size, 32,
                                               1280, 720, 2560, 1440, policy); };
        if (policy == vq::StockWork::SkipBoth)
        {
            game[21] ^= 1;
            const auto before = game;
            assert(!commit() && game == before);
            game[21] ^= 1;
        }
        assert(commit());
        if (policy == vq::StockWork::SkipBoth)
            span[native.first] = span[native.at] = 0xc0031000u;
        assert(!memcmp(game.data(), span.data(), size * 4));
        assert(!memcmp(game.data() + size, work, sizeof(work)));
    }
    // Reproduce the module's validated auto-exposure prefix. Its
    // presence outside that exact shape must leave the command unaccepted.
    {
        std::vector<uint32_t> cmd(12288, 0xffff1000u);
        cmd[0] = 0xc24a1000u;
        cmd[40] = 0x27;
        cmd[588] = 0xc0027900u;
        cmd[592] = 0xc0033700u;
        cmd[597] = 0xc0055000u;
        cmd[604] = 0xc0031500u;
        unsigned n, d, pos;
        assert(!vq::inspect(cmd.data(), cmd.size(), true, n, d, &pos) && pos == 597);
        assert(vq::inspect(cmd.data(), cmd.size(), true, n, d, &pos, true) && n == 21 && d == 1);
        std::vector<uint32_t> copy(n);
        assert(vq::copyPackets(copy.data(), cmd.data(), cmd.size(), false) == n);
        assert(!memcmp(copy.data(), cmd.data() + 588, n * 4));
        for (auto header : {0xc0055001u, 0xc0045000u, 0xc0053f00u})
        {
            cmd[597] = header;
            assert(!vq::inspect(cmd.data(), cmd.size(), true, n, d, &pos, true));
        }
        cmd[597] = 0xc0055000u;
        cmd[609] = 0xc0055000u;
        assert(!vq::inspect(cmd.data(), cmd.size(), true, n, d, &pos, true) && pos == 609);
        assert(!vq::inspect(cmd.data(), 610, true, n, d, &pos, true));
    }
    std::vector<uint32_t> frame(46);
    frame[0] = 0xc0271000;
    frame[41] = 0xc0031500;
    check_stream(frame);
    frame[40] = 1;
    check_stream(frame);
    frame[40] = 0;
    unsigned n, d;
    unsigned cursor;
    assert(!vq::inspect(frame.data(), 40, false, n, d, &cursor) && cursor == 0);
    assert(!vq::inspect(frame.data(), frame.size(), true, n, d, &cursor) && cursor == 40);
    assert(vq::inspect(frame.data(), frame.size(), false, n, d, &cursor) && cursor == frame.size());
    frame[41] = 0xc0033f00;
    assert(!vq::inspect(frame.data(), frame.size(), false, n, d, &cursor) && cursor == 41);
    assert(!vq::inspect(frame.data(), frame.size(), false, n, d));
    frame[41] = 0xc0041500;
    assert(!vq::inspect(frame.data(), frame.size(), false, n, d));
    for (int i = 1; i < argc; ++i)
    {
        FILE *f = fopen(argv[i], "rb");
        assert(f);
        frame.resize(65536);
        frame.resize(fread(frame.data(), 4, frame.size(), f));
        assert(feof(f));
        fclose(f);
        check_stream(frame);
    }
}
