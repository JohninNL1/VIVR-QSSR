// Optional arguments are the unmodified PS5_QSSRProbe command captures.
#include "../qssr_profile.h"
#include "../qssr_packets.h"
#include <cassert>
#include <cstdio>
#include <vector>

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
    for (bool extra : {false, true})
    {
        std::vector<uint32_t> game{0xc0017600, 0x207,  8,          0xc0031500, 160, 90,         1,          1,
                                   0xc0036300, 0x1234, 2,          0x80000000, 4,   0xc0031500, 480,        270,
                                   1,          1,      0xc0021000, 123,        456, 789,        0xc0004600, 0x407};
        if (extra)
            game.insert(game.end(), {0xc0017600, 0x20c, 1024, 0xc0031500, 480, 270, 1, 1});
        const unsigned n = unsigned(game.size());
        vq::Plan plan;
        assert(!vq::plan(game.data(), n, !extra, plan));
        assert(vq::plan(game.data(), n, extra, plan));
        assert(plan.at == 13 && plan.restore == 8 && plan.tail == (extra ? 10 : 2));
        unsigned need = words + plan.restore + plan.tail;
        auto b = game;
        b.resize(n + need + 1);
        auto replace = [&](unsigned room)
        { return vq::replace(b.data(), n, extra, work.data(), words, b.data() + n, room); };
        assert(!replace(need - 1) && !memcmp(b.data(), game.data(), n * 4));
        for (auto bad : {0xc0033f00u, 0xc0031501u, 0xc0032200u, 0xc1001500u})
        {
            b[13] = bad;
            auto before = b;
            assert(!replace(need) && b == before);
        }
        b[13] = game[13];
        b[14] = 240;
        assert(!replace(need));
        b[14] = 480;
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

int main(int argc, char **argv)
{
    assert(vr_profile_supported(0x13600007, 12438LL << 20));
    assert(!vr_profile_supported(0x13600007, 13654LL << 20));
    assert(!vr_profile_supported(0x13600000, 0));
    assert(!vr_profile_supported(0x13400000, 12438LL << 20));
    for (int i = -1; i < 5; ++i)
    {
        assert(!vr_profile_select(0, 1, i) && !vr_profile_select(1, 0, i));
        assert(vr_profile_select(1, 1, i) == (i >= 1 && i <= 3 ? i : 0));
    }
    assert(VR_QSSR_60 == 2 && VR_QSSR_40 == 3);
    assert(vr_profile_confirm(VR_QSSR_40, 0, 1) == VR_QSSR_60);
    assert(vr_profile_confirm(VR_QSSR_40, 1, 0) == VR_QSSR_60);
    assert(vr_profile_confirm(VR_QSSR_40, 1, 1) == VR_QSSR_40);
    for (int mode : {VR_60, VR_QSSR_60, VR_QSSR_40})
    {
        const bool fast = mode == VR_QSSR_40;
        assert(vr_profile_qssr(mode) == (mode != VR_60));
        assert(vr_profile_fps(mode) == (fast ? 40u : 30u));
        float t[3]{};
        const unsigned n = vr_profile_times(mode, t);
        assert(n == (fast ? 3u : 2u) && t[n-1] == 1.f);
        for (unsigned j = 0; j < n; ++j)
            assert(t[j] == float(j+1)/float(n));
        unsigned views = 0;
        for (int i = 1; i <= 120; ++i)
        {
            assert(!vr_profile_repeat(VR_STOCK, i));
            views += !vr_profile_repeat(mode, i);
            assert(views == (fast ? unsigned(i) : unsigned(i + 1) / 2));
        }
        assert(views == n * vr_profile_fps(mode));
        assert(views - vr_profile_fps(mode) == (fast ? 80u : 30u));
    }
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
    surface(uav, 3840, 2160, 0x47, 4);
    memcpy(srv, uav, sizeof(srv));
    assert(vq::surfaces(in, uav, srv));
    srv[0] = 5;
    assert(!vq::surfaces(in, uav, srv));
    srv[0] = uav[0] = 3;
    assert(!vq::surfaces(in, uav, srv));
    srv[0] = uav[0] = 4;
    surface(in[0], 1920, 1080, 0x1d, 1);
    assert(!vq::surfaces(in, uav, srv));
    std::vector<uint32_t> frame(46);
    frame[0] = 0xc0271000;
    frame[41] = 0xc0031500;
    check_stream(frame);
    frame[40] = 1;
    check_stream(frame);
    frame[40] = 0;
    unsigned n, d;
    frame[41] = 0xc0033f00;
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
