#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>

#include "Config.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <unordered_map>

namespace vortex::payload {

struct DxgiConstants {
    float texelX, texelY, sat, con;
    float shp, warm, bloom, lift;
    float mblur, vig, hdr, amb;
    float fpsScale, blendPrev, keepAccum, isFlow;
    float dirX, dirY, mixB, pad0;
};

static const char* kDxgiHlsl = R"(
Texture2D<float4> tCur      : register(t0);
Texture2D<float4> tPrev     : register(t1);
Texture2D<float4> tFlow     : register(t2);
Texture2D<float4> tBloom    : register(t3);
Texture2D<float4> tAccum    : register(t4);
SamplerState      sLin      : register(s0);

cbuffer Params : register(b0) {
    float4 p0; // texelX, texelY, sat, con
    float4 p1; // shp, warm, bloom, lift
    float4 p2; // mblur, vig, hdr, amb
    float4 p3; // fpsScale, blendPrev, keepAccum, isFlow
    float4 p4; // dirX, dirY, mixB, pad
};

struct VSOut {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

VSOut VSMain(uint id : SV_VertexID) {
    VSOut o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    return o;
}

float Luma(float3 c) {
    return dot(c, float3(0.299, 0.587, 0.114));
}

float4 PSCopy(VSOut i) : SV_Target {
    float3 a = tCur.SampleLevel(sLin, i.uv, 0).rgb;
    if (p4.z > 0.001) {
        float3 b = tPrev.SampleLevel(sLin, i.uv, 0).rgb;
        a = lerp(a, b, p4.z);
    }
    return float4(a, 1.0);
}

float4 PSBright(VSOut i) : SV_Target {
    float2 o = p0.xy * 1.5;
    float3 c = 0.40 * tCur.SampleLevel(sLin, i.uv, 0).rgb;
    c += 0.15 * tCur.SampleLevel(sLin, i.uv + float2( o.x,  o.y), 0).rgb;
    c += 0.15 * tCur.SampleLevel(sLin, i.uv + float2(-o.x,  o.y), 0).rgb;
    c += 0.15 * tCur.SampleLevel(sLin, i.uv + float2( o.x, -o.y), 0).rgb;
    c += 0.15 * tCur.SampleLevel(sLin, i.uv + float2(-o.x, -o.y), 0).rgb;
    float l = max(c.r, max(c.g, c.b));
    return float4(c * smoothstep(0.50, 0.90, l), 1.0);
}

float4 PSBlur(VSOut i) : SV_Target {
    float2 dir = p4.xy;
    float4 s0  = tCur.SampleLevel(sLin, i.uv, 0);
    float4 s1a = tCur.SampleLevel(sLin, i.uv + dir * 1.384615, 0);
    float4 s1b = tCur.SampleLevel(sLin, i.uv - dir * 1.384615, 0);
    float4 s2a = tCur.SampleLevel(sLin, i.uv + dir * 3.230769, 0);
    float4 s2b = tCur.SampleLevel(sLin, i.uv - dir * 3.230769, 0);
    if (p3.w > 0.5) {
        float w0  = 0.227027 * (0.15 + s0.a);
        float w1a = 0.316216 * (0.15 + s1a.a);
        float w1b = 0.316216 * (0.15 + s1b.a);
        float w2a = 0.070270 * (0.15 + s2a.a);
        float w2b = 0.070270 * (0.15 + s2b.a);
        float wSum = w0 + w1a + w1b + w2a + w2b;
        float2 avgVel = (s0.rg * w0 + s1a.rg * w1a + s1b.rg * w1b + s2a.rg * w2a + s2b.rg * w2b) / wSum;
        float blurConf = s0.b * 0.227027 + (s1a.b + s1b.b) * 0.316216 + (s2a.b + s2b.b) * 0.070270;
        float blurEner = s0.a * 0.227027 + (s1a.a + s1b.a) * 0.316216 + (s2a.a + s2b.a) * 0.070270;
        float maxConf = max(s0.b, max(max(s1a.b, s1b.b), max(s2a.b, s2b.b)) * 0.85);
        float maxEner = max(s0.a, max(max(s1a.a, s1b.a), max(s2a.a, s2b.a)) * 0.85);
        return float4(avgVel, lerp(blurConf, maxConf, 0.45), lerp(blurEner, maxEner, 0.45));
    }
    float4 outv = s0 * 0.227027 + (s1a + s1b) * 0.316216 + (s2a + s2b) * 0.070270;
    return float4(outv.rgb, 1.0);
}

float4 PSFlow(VSOut i) : SV_Target {
    float2 stepUv = p0.xy * 3.0;
    float c0 = Luma(tCur.SampleLevel(sLin, i.uv, 0).rgb);
    float p0L = Luma(tPrev.SampleLevel(sLin, i.uv, 0).rgb);
    float diff0 = abs(c0 - p0L);
    float localMax = max(diff0, max(
        max(abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv + float2(stepUv.x * 2.0, 0), 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv + float2(stepUv.x * 2.0, 0), 0.002, 0.998), 0).rgb)),
            abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv - float2(stepUv.x * 2.0, 0), 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv - float2(stepUv.x * 2.0, 0), 0.002, 0.998), 0).rgb))),
        max(abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv + float2(0, stepUv.y * 2.0), 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv + float2(0, stepUv.y * 2.0), 0.002, 0.998), 0).rgb)),
            abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv - float2(0, stepUv.y * 2.0), 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv - float2(0, stepUv.y * 2.0), 0.002, 0.998), 0).rgb)))));

    float gDiff =
        abs(Luma(tCur.SampleLevel(sLin, float2(0.25, 0.25), 0).rgb) - Luma(tPrev.SampleLevel(sLin, float2(0.25, 0.25), 0).rgb)) +
        abs(Luma(tCur.SampleLevel(sLin, float2(0.75, 0.25), 0).rgb) - Luma(tPrev.SampleLevel(sLin, float2(0.75, 0.25), 0).rgb)) +
        abs(Luma(tCur.SampleLevel(sLin, float2(0.50, 0.50), 0).rgb) - Luma(tPrev.SampleLevel(sLin, float2(0.50, 0.50), 0).rgb)) +
        abs(Luma(tCur.SampleLevel(sLin, float2(0.25, 0.75), 0).rgb) - Luma(tPrev.SampleLevel(sLin, float2(0.25, 0.75), 0).rgb)) +
        abs(Luma(tCur.SampleLevel(sLin, float2(0.75, 0.75), 0).rgb) - Luma(tPrev.SampleLevel(sLin, float2(0.75, 0.75), 0).rgb));

    float4 prevEnc = tFlow.SampleLevel(sLin, i.uv, 0);
    float2 prevF = (prevEnc.rg - 0.5) * 0.11;
    if (localMax < 0.008 && gDiff < 0.012) {
        float2 holdF = prevF * 0.94;
        return float4(clamp(holdF / 0.11 + 0.5, 0, 1), clamp(prevEnc.b * 0.94, 0, 1), clamp(prevEnc.a * 0.94, 0, 1));
    }

    float Axx = 0, Ayy = 0, Axy = 0, bxt = 0, byt = 0;
    const float2 offs[5] = {
        float2(0,0), float2(stepUv.x,0), float2(-stepUv.x,0), float2(0,stepUv.y), float2(0,-stepUv.y)
    };
    [unroll] for (int k = 0; k < 5; ++k) {
        float2 p = clamp(i.uv + offs[k], 0.002, 0.998);
        float ix = (Luma(tCur.SampleLevel(sLin, p + float2(stepUv.x, 0), 0).rgb) - Luma(tCur.SampleLevel(sLin, p - float2(stepUv.x, 0), 0).rgb)) * 0.5;
        float iy = (Luma(tCur.SampleLevel(sLin, p + float2(0, stepUv.y), 0).rgb) - Luma(tCur.SampleLevel(sLin, p - float2(0, stepUv.y), 0).rgb)) * 0.5;
        float it = Luma(tCur.SampleLevel(sLin, p, 0).rgb) - Luma(tPrev.SampleLevel(sLin, p, 0).rgb);
        Axx += ix * ix; Ayy += iy * iy; Axy += ix * iy;
        bxt -= ix * it; byt -= iy * it;
    }
    float d0 = Axx + 0.0020, d1 = Ayy + 0.0020;
    float det = d0 * d1 - Axy * Axy + 1e-5;
    float2 flow = clamp(float2(d1 * bxt - Axy * byt, d0 * byt - Axy * bxt) / det * stepUv, -0.055, 0.055);

    const float2 dirs[8] = {
        float2(1,0), float2(-1,0), float2(0,1), float2(0,-1),
        float2(0.707,0.707), float2(-0.707,0.707), float2(0.707,-0.707), float2(-0.707,-0.707)
    };
    float2 bestCand = 0;
    float bestErr = diff0 + 0.5 * abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv + stepUv, 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv + stepUv, 0.002, 0.998), 0).rgb));
    if (diff0 > 0.012) {
        [unroll] for (int c = 0; c < 8; ++c) {
            float2 dv1 = dirs[c] * 0.014;
            float e1 = abs(c0 - Luma(tPrev.SampleLevel(sLin, clamp(i.uv - dv1, 0.002, 0.998), 0).rgb)) +
                       0.5 * abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv + stepUv, 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv + stepUv - dv1, 0.002, 0.998), 0).rgb));
            if (e1 < bestErr * 0.80) { bestErr = e1; bestCand = dv1; }
            float2 dv2 = dirs[c] * 0.028;
            float e2 = abs(c0 - Luma(tPrev.SampleLevel(sLin, clamp(i.uv - dv2, 0.002, 0.998), 0).rgb)) +
                       0.5 * abs(Luma(tCur.SampleLevel(sLin, clamp(i.uv + stepUv, 0.002, 0.998), 0).rgb) - Luma(tPrev.SampleLevel(sLin, clamp(i.uv + stepUv - dv2, 0.002, 0.998), 0).rgb));
            if (e2 < bestErr * 0.80) { bestErr = e2; bestCand = dv2; }
        }
    }
    if (length(bestCand) > 0.001) flow = lerp(flow, bestCand * 1.15, 0.72);

    float energy = smoothstep(0.008, 0.110, diff0);
    float conf = max(smoothstep(0.0005, 0.018, Axx + Ayy), energy * 0.80) * energy;
    flow *= energy;

    float a = clamp(max(1.0 - p3.y, energy * 0.72), 0.18, 0.82);
    float2 outF = lerp(prevF * 0.90, flow, a);
    return float4(clamp(outF / 0.11 + 0.5, 0, 1), clamp(lerp(prevEnc.b * 0.88, conf, a), 0, 1), clamp(lerp(prevEnc.a * 0.88, energy, a), 0, 1));
}

float4 PSComp(VSOut i) : SV_Target {
    float3 cur = tCur.SampleLevel(sLin, i.uv, 0).rgb;
    float3 color = cur;
    float mblur = p2.x;
    float flowMag = 0.0;

    if (mblur > 0.001) {
        float4 f = tFlow.SampleLevel(sLin, i.uv, 0);
        float2 vel = (f.rg - 0.5) * 0.11;
        float conf = f.b;
        float energy = f.a;
        float2 blurVec = vel * mblur * (0.65 + 0.75 * conf) * p3.x;
        float mag = length(blurVec);
        flowMag = clamp(mag * 32.0, 0.0, 1.0);
        if (mag > 0.036) blurVec *= (0.036 / mag);
        if (mag > 0.00025) {
            float ign = frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715))));
            float jitter = (ign - 0.5) * (1.0 / 11.0);
            float3 sum = 0;
            float wSum = 0;
            [unroll] for (int k = -10; k <= 10; ++k) {
                float t = (float(k) / 10.5) + jitter;
                float w = exp(-t * t * 1.25);
                sum += tCur.SampleLevel(sLin, clamp(i.uv + blurVec * t, 0.001, 0.999), 0).rgb * w;
                wSum += w;
            }
            float act = smoothstep(0.00025, 0.0014, mag);
            color = lerp(cur, sum / wSum, act);
        }
    }

    float shp = p1.x;
    if (shp > 0.001) {
        float3 n = tCur.SampleLevel(sLin, i.uv + float2(0, p0.y), 0).rgb;
        float3 s = tCur.SampleLevel(sLin, i.uv - float2(0, p0.y), 0).rgb;
        float3 e = tCur.SampleLevel(sLin, i.uv + float2(p0.x, 0), 0).rgb;
        float3 w = tCur.SampleLevel(sLin, i.uv - float2(p0.x, 0), 0).rgb;
        float3 avg = 0.25 * (n + s + e + w);
        float3 minC = min(color, min(min(n, s), min(e, w)));
        float3 maxC = max(color, max(max(n, s), max(e, w)));
        float3 sharp = color + (color - avg) * (shp * 1.15 * (1.0 - 0.60 * flowMag * mblur));
        color = lerp(sharp, clamp(sharp, minC - 0.08 * shp, maxC + 0.08 * shp), 0.65);
    }

    float warm = p1.y;
    if (abs(warm) > 0.001) {
        color *= float3(1.0 + warm * 0.24, 1.0 + warm * 0.04, 1.0 - warm * 0.26);
    }
    if (abs(p0.w - 1.0) > 0.001) color = max((color - 0.5) * p0.w + 0.5, 0.0);
    if (abs(p0.z - 1.0) > 0.001) {
        float luma = dot(color, float3(0.2126, 0.7152, 0.0722));
        color = lerp(float3(luma, luma, luma), color, p0.z);
    }
    float hdr = p2.z;
    if (hdr > 0.001) {
        float3 x = clamp(color, 0.0, 1.0);
        float lumH = dot(x, float3(0.2126, 0.7152, 0.0722));
        float mask = smoothstep(0.08, 0.55, lumH);
        color = lerp(color, x * x * (3.0 - 2.0 * x), hdr * 0.55 * mask) + hdr * 0.07 * x * (1.0 - x);
    }
    float lift = p1.w;
    if (lift > 0.001) {
        float lum = dot(clamp(color, 0.0, 1.0), float3(0.2126, 0.7152, 0.0722));
        color += lift * 0.72 * pow(1.0 - clamp(lum * 1.35, 0.0, 1.0), 1.5);
    }
    float bloom = p1.z, amb = p2.w;
    if (bloom > 0.001 || amb > 0.001) {
        float3 b = tBloom.SampleLevel(sLin, i.uv, 0).rgb;
        if (bloom > 0.001) color += b * (bloom * 1.35);
        if (amb > 0.001) color += b * (amb * 0.28) + amb * 0.045;
    }
    float vig = p2.y;
    if (vig > 0.001) {
        float2 dv = (i.uv - 0.5) * float2(1.0, 0.88);
        color *= 1.0 - vig * 0.62 * smoothstep(0.32, 0.92, dot(dv, dv) * 1.9);
    }
    return float4(clamp(color, 0.0, 1.0), 1.0);
}
)";

struct DxgiRT {
    ID3D11Texture2D* tex = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    UINT w = 0, h = 0;

    void Release() {
        if (rtv) { rtv->Release(); rtv = nullptr; }
        if (srv) { srv->Release(); srv = nullptr; }
        if (tex) { tex->Release(); tex = nullptr; }
        w = h = 0;
    }
};

struct DxgiSwapState {
    CRITICAL_SECTION lock{};
    bool lockInit = false;
    IDXGISwapChain* sc = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;

    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* psCopy = nullptr;
    ID3D11PixelShader* psBright = nullptr;
    ID3D11PixelShader* psBlur = nullptr;
    ID3D11PixelShader* psFlow = nullptr;
    ID3D11PixelShader* psComp = nullptr;
    ID3D11Buffer* cb = nullptr;
    ID3D11SamplerState* smp = nullptr;
    ID3D11RasterizerState* rs = nullptr;
    ID3D11BlendState* bs = nullptr;
    ID3D11DepthStencilState* dss = nullptr;

    DxgiRT srcCopy{};
    DxgiRT prev{};
    DxgiRT accum[2]{};
    int accumIdx = 0;
    DxgiRT flow[2]{};
    int flowIdx = 0;
    DxgiRT flowTemp{};
    DxgiRT bloom[2]{};

    bool shadersReady = false;
    bool shadersFailed = false;
    bool hasHistory = false;
    float emaDtMs = 16.67f;
    UINT width = 0, height = 0;
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
    HWND hwnd = nullptr;
    bool isChildHwnd = false;
    char hwndClass[64]{};
    uint64_t totalSwaps = 0;
    uint64_t enhancedSwaps = 0;
    ULONGLONG lastSwapMs = 0;
    LARGE_INTEGER lastQpc{};
    int failCode = 0;

    DxgiSwapState() {
        InitializeCriticalSection(&lock);
        lockInit = true;
    }
    ~DxgiSwapState() {
        ReleaseTargets();
        if (vs) vs->Release();
        if (psCopy) psCopy->Release();
        if (psBright) psBright->Release();
        if (psBlur) psBlur->Release();
        if (psFlow) psFlow->Release();
        if (psComp) psComp->Release();
        if (cb) cb->Release();
        if (smp) smp->Release();
        if (rs) rs->Release();
        if (bs) bs->Release();
        if (dss) dss->Release();
        if (ctx) ctx->Release();
        if (dev) dev->Release();
        if (lockInit) DeleteCriticalSection(&lock);
    }
    void ReleaseTargets() {
        srcCopy.Release();
        prev.Release();
        accum[0].Release(); accum[1].Release();
        flow[0].Release(); flow[1].Release(); flowTemp.Release();
        bloom[0].Release(); bloom[1].Release();
        hasHistory = false;
    }
};

class DxgiPostManager {
public:
    static DxgiPostManager& Instance() {
        static DxgiPostManager* inst = new DxgiPostManager();
        return *inst;
    }

    struct SummarySnapshot {
        uint64_t totalSwaps = 0;
        uint64_t enhancedSwaps = 0;
        int w = 0, h = 0;
        int failCode = 0;
        bool fxOk = false;
        char hwndClass[64]{};
    };

    void OnPresent(IDXGISwapChain* sc, bool glOwnsChildViewport) {
        if (!sc) return;

        DXGI_SWAP_CHAIN_DESC desc{};
        if (FAILED(sc->GetDesc(&desc))) return;

        LARGE_INTEGER nowQpc{}, freqQpc{};
        QueryPerformanceCounter(&nowQpc);
        QueryPerformanceFrequency(&freqQpc);
        ULONGLONG nowMs = GetTickCount64();

        AcquireSRWLockExclusive(&m_lock);
        auto& up = m_states[reinterpret_cast<uintptr_t>(sc)];
        if (!up) up = std::make_unique<DxgiSwapState>();
        DxgiSwapState* st = up.get();
        EnterCriticalSection(&st->lock);
        st->sc = sc;
        st->hwnd = desc.OutputWindow;
        if (st->hwnd && IsWindow(st->hwnd)) {
            HWND root = GetAncestor(st->hwnd, GA_ROOT);
            st->isChildHwnd = (root && root != st->hwnd);
            GetClassNameA(st->hwnd, st->hwndClass, sizeof(st->hwndClass));
        }
        float dtMs = 16.67f;
        if (st->lastQpc.QuadPart != 0 && freqQpc.QuadPart > 0) {
            double ms = static_cast<double>(nowQpc.QuadPart - st->lastQpc.QuadPart) * 1000.0 /
                        static_cast<double>(freqQpc.QuadPart);
            if (ms > 0.05 && ms < 2000.0) dtMs = static_cast<float>((std::min)(100.0, ms));
        }
        st->lastQpc = nowQpc;
        st->lastSwapMs = nowMs;
        ++st->totalSwaps;
        st->width = desc.BufferDesc.Width;
        st->height = desc.BufferDesc.Height;
        ReleaseSRWLockExclusive(&m_lock);

        if (glOwnsChildViewport && !st->isChildHwnd) {
            LeaveCriticalSection(&st->lock);
            return;
        }
        if (st->width < 200 || st->height < 160) {
            LeaveCriticalSection(&st->lock);
            return;
        }

        VisualConfig cfg = ConfigStore::Instance().GetSnapshot(true);
        if (!cfg.ShouldEnhance()) {
            LeaveCriticalSection(&st->lock);
            return;
        }

        if (ApplyDxgiFx(*st, cfg, dtMs)) {
            ++st->enhancedSwaps;
        }
        LeaveCriticalSection(&st->lock);
    }

    SummarySnapshot BuildSummary() {
        SummarySnapshot out{};
        AcquireSRWLockShared(&m_lock);
        for (const auto& kv : m_states) {
            const auto& s = *kv.second;
            out.totalSwaps += s.totalSwaps;
            out.enhancedSwaps += s.enhancedSwaps;
            if (static_cast<int>(s.width) * static_cast<int>(s.height) > out.w * out.h) {
                out.w = static_cast<int>(s.width);
                out.h = static_cast<int>(s.height);
                out.failCode = s.failCode;
                out.fxOk = (s.shadersReady && s.failCode == 0 && s.enhancedSwaps > 0);
                strncpy_s(out.hwndClass, sizeof(out.hwndClass), s.hwndClass, _TRUNCATE);
            }
        }
        ReleaseSRWLockShared(&m_lock);
        return out;
    }

    void ClearAll() {
        AcquireSRWLockExclusive(&m_lock);
        m_states.clear();
        ReleaseSRWLockExclusive(&m_lock);
    }

private:
    DxgiPostManager() { InitializeSRWLock(&m_lock); }

    static DXGI_FORMAT StripSrgb(DXGI_FORMAT fmt) {
        if (fmt == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) return DXGI_FORMAT_B8G8R8A8_UNORM;
        if (fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) return DXGI_FORMAT_R8G8B8A8_UNORM;
        return fmt;
    }

    static bool EnsureRT(ID3D11Device* dev, DxgiRT& rt, UINT w, UINT h, DXGI_FORMAT fmt, bool needRtv) {
        if (rt.w == w && rt.h == h && rt.tex && rt.srv && (!needRtv || rt.rtv)) return true;
        rt.Release();
        D3D11_TEXTURE2D_DESC td{};
        td.Width = w;
        td.Height = h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = fmt;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | (needRtv ? D3D11_BIND_RENDER_TARGET : 0);
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &rt.tex))) return false;
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = fmt;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MipLevels = 1;
        if (FAILED(dev->CreateShaderResourceView(rt.tex, &sd, &rt.srv))) return false;
        if (needRtv) {
            if (FAILED(dev->CreateRenderTargetView(rt.tex, nullptr, &rt.rtv))) return false;
        }
        rt.w = w;
        rt.h = h;
        return true;
    }

    static bool EnsureShaders(DxgiSwapState& st) {
        if (st.shadersReady) return true;
        if (st.shadersFailed) return false;
        if (!st.dev) {
            if (FAILED(st.sc->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&st.dev)))) {
                st.failCode = 101; st.shadersFailed = true; return false;
            }
            st.dev->GetImmediateContext(&st.ctx);
        }

        HMODULE hComp = LoadLibraryW(L"d3dcompiler_47.dll");
        if (!hComp) hComp = LoadLibraryW(L"d3dcompiler_43.dll");
        if (!hComp) { st.failCode = 102; st.shadersFailed = true; return false; }

        using PFN_D3DCompile = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*,
                                                LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);
        auto fnCompile = reinterpret_cast<PFN_D3DCompile>(GetProcAddress(hComp, "D3DCompile"));
        if (!fnCompile) { st.failCode = 102; st.shadersFailed = true; return false; }

        auto compile = [&](const char* entry, const char* target, ID3DBlob** outBlob) -> bool {
            ID3DBlob* err = nullptr;
            HRESULT hr = fnCompile(kDxgiHlsl, std::strlen(kDxgiHlsl), "vortex.hlsl", nullptr, nullptr,
                                   entry, target, 0, 0, outBlob, &err);
            if (err) err->Release();
            return SUCCEEDED(hr) && *outBlob != nullptr;
        };

        ID3DBlob* bVS = nullptr, * bCopy = nullptr, * bBright = nullptr, * bBlur = nullptr, * bFlow = nullptr, * bComp = nullptr;
        bool ok = compile("VSMain", "vs_4_0", &bVS) &&
                  compile("PSCopy", "ps_4_0", &bCopy) &&
                  compile("PSBright", "ps_4_0", &bBright) &&
                  compile("PSBlur", "ps_4_0", &bBlur) &&
                  compile("PSFlow", "ps_4_0", &bFlow) &&
                  compile("PSComp", "ps_4_0", &bComp);
        if (ok) {
            ok = SUCCEEDED(st.dev->CreateVertexShader(bVS->GetBufferPointer(), bVS->GetBufferSize(), nullptr, &st.vs)) &&
                 SUCCEEDED(st.dev->CreatePixelShader(bCopy->GetBufferPointer(), bCopy->GetBufferSize(), nullptr, &st.psCopy)) &&
                 SUCCEEDED(st.dev->CreatePixelShader(bBright->GetBufferPointer(), bBright->GetBufferSize(), nullptr, &st.psBright)) &&
                 SUCCEEDED(st.dev->CreatePixelShader(bBlur->GetBufferPointer(), bBlur->GetBufferSize(), nullptr, &st.psBlur)) &&
                 SUCCEEDED(st.dev->CreatePixelShader(bFlow->GetBufferPointer(), bFlow->GetBufferSize(), nullptr, &st.psFlow)) &&
                 SUCCEEDED(st.dev->CreatePixelShader(bComp->GetBufferPointer(), bComp->GetBufferSize(), nullptr, &st.psComp));
        }
        if (bVS) bVS->Release();
        if (bCopy) bCopy->Release();
        if (bBright) bBright->Release();
        if (bBlur) bBlur->Release();
        if (bFlow) bFlow->Release();
        if (bComp) bComp->Release();
        if (!ok) { st.failCode = 103; st.shadersFailed = true; return false; }

        D3D11_BUFFER_DESC cbd{};
        cbd.ByteWidth = sizeof(DxgiConstants);
        cbd.Usage = D3D11_USAGE_DEFAULT;
        cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        st.dev->CreateBuffer(&cbd, nullptr, &st.cb);

        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        st.dev->CreateSamplerState(&sd, &st.smp);

        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        st.dev->CreateRasterizerState(&rd, &st.rs);

        D3D11_BLEND_DESC bd{};
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        st.dev->CreateBlendState(&bd, &st.bs);

        D3D11_DEPTH_STENCIL_DESC dsd{};
        st.dev->CreateDepthStencilState(&dsd, &st.dss);

        st.shadersReady = (st.vs && st.psComp && st.cb && st.smp);
        if (!st.shadersReady) st.failCode = 104;
        return st.shadersReady;
    }

    bool ApplyDxgiFx(DxgiSwapState& st, const VisualConfig& cfg, float dtMs) {
        if (!EnsureShaders(st)) return false;

        ID3D11Texture2D* backbuf = nullptr;
        if (FAILED(st.sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backbuf))) || !backbuf) {
            st.failCode = 105;
            return false;
        }

        D3D11_TEXTURE2D_DESC bbDesc{};
        backbuf->GetDesc(&bbDesc);
        if (bbDesc.SampleDesc.Count > 1) {
            backbuf->Release();
            st.failCode = 106;
            return false;
        }
        UINT w = bbDesc.Width, h = bbDesc.Height;
        DXGI_FORMAT texFmt = StripSrgb(bbDesc.Format);
        if (texFmt != DXGI_FORMAT_B8G8R8A8_UNORM && texFmt != DXGI_FORMAT_R8G8B8A8_UNORM &&
            texFmt != DXGI_FORMAT_R16G16B16A16_FLOAT && texFmt != DXGI_FORMAT_R10G10B10A2_UNORM) {
            texFmt = DXGI_FORMAT_R8G8B8A8_UNORM;
        }

        bool needMotion = (cfg.mblur > 0.001f);
        bool needBloom = (cfg.bloom > 0.001f || cfg.amb > 0.001f);
        if (st.width != w || st.height != h || st.fmt != texFmt) {
            st.ReleaseTargets();
            st.fmt = texFmt;
        }

        if (!EnsureRT(st.dev, st.srcCopy, w, h, texFmt, false)) {
            backbuf->Release();
            return false;
        }
        if (needMotion) {
            UINT fw = (std::max)(32u, w / 6), fh = (std::max)(32u, h / 6);
            if (!EnsureRT(st.dev, st.prev, w, h, texFmt, true) ||
                !EnsureRT(st.dev, st.flow[0], fw, fh, DXGI_FORMAT_R8G8B8A8_UNORM, true) ||
                !EnsureRT(st.dev, st.flow[1], fw, fh, DXGI_FORMAT_R8G8B8A8_UNORM, true) ||
                !EnsureRT(st.dev, st.flowTemp, fw, fh, DXGI_FORMAT_R8G8B8A8_UNORM, true)) {
                backbuf->Release();
                return false;
            }
        }
        if (needBloom) {
            UINT bw = (std::max)(32u, w / 4), bh = (std::max)(32u, h / 4);
            if (!EnsureRT(st.dev, st.bloom[0], bw, bh, texFmt, true) ||
                !EnsureRT(st.dev, st.bloom[1], bw, bh, texFmt, true)) {
                backbuf->Release();
                return false;
            }
        }

        ID3D11RenderTargetView* bbRtv = nullptr;
        D3D11_RENDER_TARGET_VIEW_DESC rtvd{};
        rtvd.Format = bbDesc.Format;
        rtvd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        if (FAILED(st.dev->CreateRenderTargetView(backbuf, &rtvd, &bbRtv))) {
            backbuf->Release();
            return false;
        }

        // Save D3D11 pipeline state
        ID3D11RenderTargetView* oldRtvs[4]{};
        ID3D11DepthStencilView* oldDsv = nullptr;
        st.ctx->OMGetRenderTargets(4, oldRtvs, &oldDsv);
        D3D11_VIEWPORT oldVps[8]{};
        UINT numVps = 8;
        st.ctx->RSGetViewports(&numVps, oldVps);
        ID3D11RasterizerState* oldRs = nullptr;
        st.ctx->RSGetState(&oldRs);
        ID3D11BlendState* oldBs = nullptr;
        float oldBlendF[4]{};
        UINT oldMask = 0;
        st.ctx->OMGetBlendState(&oldBs, oldBlendF, &oldMask);
        ID3D11DepthStencilState* oldDss = nullptr;
        UINT oldRef = 0;
        st.ctx->OMGetDepthStencilState(&oldDss, &oldRef);
        ID3D11VertexShader* oldVs = nullptr;
        ID3D11PixelShader* oldPs = nullptr;
        st.ctx->VSGetShader(&oldVs, nullptr, nullptr);
        st.ctx->PSGetShader(&oldPs, nullptr, nullptr);
        ID3D11InputLayout* oldIl = nullptr;
        st.ctx->IAGetInputLayout(&oldIl);
        D3D11_PRIMITIVE_TOPOLOGY oldTopo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        st.ctx->IAGetPrimitiveTopology(&oldTopo);
        ID3D11ShaderResourceView* oldSrvs[5]{};
        st.ctx->PSGetShaderResources(0, 5, oldSrvs);
        ID3D11SamplerState* oldSmps[1]{};
        st.ctx->PSGetSamplers(0, 1, oldSmps);
        ID3D11Buffer* oldCbs[1]{};
        st.ctx->PSGetConstantBuffers(0, 1, oldCbs);

        // Capture current backbuffer
        st.ctx->CopyResource(st.srcCopy.tex, backbuf);

        st.ctx->IASetInputLayout(nullptr);
        st.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        st.ctx->VSSetShader(st.vs, nullptr, 0);
        st.ctx->RSSetState(st.rs);
        float bf[4]{ 0, 0, 0, 0 };
        st.ctx->OMSetBlendState(st.bs, bf, 0xFFFFFFFF);
        st.ctx->OMSetDepthStencilState(st.dss, 0);
        st.ctx->PSSetSamplers(0, 1, &st.smp);
        st.ctx->PSSetConstantBuffers(0, 1, &st.cb);

        st.emaDtMs = st.emaDtMs * 0.85f + dtMs * 0.15f;
        float ratio = 16.67f / (std::max)(7.0f, st.emaDtMs);

        DxgiConstants c{};
        c.texelX = 1.0f / static_cast<float>(w);
        c.texelY = 1.0f / static_cast<float>(h);
        c.sat = cfg.sat; c.con = cfg.con; c.shp = cfg.shp; c.warm = cfg.warm;
        c.bloom = cfg.bloom; c.lift = cfg.lift; c.mblur = cfg.mblur; c.vig = cfg.vig;
        c.hdr = cfg.hdr; c.amb = cfg.amb;
        c.fpsScale = std::pow((std::max)(0.50f, (std::min)(2.20f, ratio)), 0.65f);
        c.blendPrev = std::exp(-st.emaDtMs / 40.0f);
        if (cfg.smooth) c.blendPrev = (std::max)(0.45f, (std::min)(0.86f, c.blendPrev));
        c.keepAccum = 0.0f;

        auto setVp = [&](UINT vw, UINT vh) {
            D3D11_VIEWPORT vp{ 0, 0, static_cast<float>(vw), static_cast<float>(vh), 0.0f, 1.0f };
            st.ctx->RSSetViewports(1, &vp);
        };
        auto drawTri = [&]() {
            st.ctx->UpdateSubresource(st.cb, 0, nullptr, &c, 0, 0);
            st.ctx->Draw(3, 0);
        };
        ID3D11ShaderResourceView* nullSrvs[5]{};

        if (needMotion && !st.hasHistory) {
            st.ctx->PSSetShader(st.psCopy, nullptr, 0);
            setVp(w, h);
            c.mixB = 0.0f;
            st.ctx->PSSetShaderResources(0, 1, &st.srcCopy.srv);
            st.ctx->OMSetRenderTargets(1, &st.prev.rtv, nullptr);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);
            st.hasHistory = true;
        }

        ID3D11ShaderResourceView* activeFlowSrv = needMotion ? st.flow[st.flowIdx].srv : st.srcCopy.srv;
        if (needMotion) {
            int nextFlow = st.flowIdx ^ 1;
            UINT fw = st.flow[0].w, fh = st.flow[0].h;
            setVp(fw, fh);
            st.ctx->OMSetRenderTargets(1, &st.flow[nextFlow].rtv, nullptr);
            st.ctx->PSSetShader(st.psFlow, nullptr, 0);
            ID3D11ShaderResourceView* srvs[3]{ st.srcCopy.srv, st.prev.srv, st.flow[st.flowIdx].srv };
            st.ctx->PSSetShaderResources(0, 3, srvs);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);

            c.isFlow = 1.0f;
            st.ctx->PSSetShader(st.psBlur, nullptr, 0);
            c.dirX = 1.45f / static_cast<float>(fw); c.dirY = 0.0f;
            st.ctx->OMSetRenderTargets(1, &st.flowTemp.rtv, nullptr);
            st.ctx->PSSetShaderResources(0, 1, &st.flow[nextFlow].srv);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);

            c.dirX = 0.0f; c.dirY = 1.45f / static_cast<float>(fh);
            st.ctx->OMSetRenderTargets(1, &st.flow[nextFlow].rtv, nullptr);
            st.ctx->PSSetShaderResources(0, 1, &st.flowTemp.srv);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);

            st.flowIdx = nextFlow;
            activeFlowSrv = st.flow[nextFlow].srv;
        }

        ID3D11ShaderResourceView* activeBloomSrv = st.srcCopy.srv;
        if (needBloom) {
            UINT bw = st.bloom[0].w, bh = st.bloom[0].h;
            setVp(bw, bh);
            st.ctx->OMSetRenderTargets(1, &st.bloom[0].rtv, nullptr);
            st.ctx->PSSetShader(st.psBright, nullptr, 0);
            st.ctx->PSSetShaderResources(0, 1, &st.srcCopy.srv);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);

            c.isFlow = 0.0f;
            st.ctx->PSSetShader(st.psBlur, nullptr, 0);
            c.dirX = 1.75f / static_cast<float>(bw); c.dirY = 0.0f;
            st.ctx->OMSetRenderTargets(1, &st.bloom[1].rtv, nullptr);
            st.ctx->PSSetShaderResources(0, 1, &st.bloom[0].srv);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);

            c.dirX = 0.0f; c.dirY = 1.75f / static_cast<float>(bh);
            st.ctx->OMSetRenderTargets(1, &st.bloom[0].rtv, nullptr);
            st.ctx->PSSetShaderResources(0, 1, &st.bloom[1].srv);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);
            activeBloomSrv = st.bloom[0].srv;
        }

        setVp(w, h);
        st.ctx->OMSetRenderTargets(1, &bbRtv, nullptr);
        st.ctx->PSSetShader(st.psComp, nullptr, 0);
        ID3D11ShaderResourceView* compSrvs[5]{
            st.srcCopy.srv, st.srcCopy.srv, activeFlowSrv, activeBloomSrv, st.srcCopy.srv
        };
        st.ctx->PSSetShaderResources(0, 5, compSrvs);
        drawTri();
        st.ctx->PSSetShaderResources(0, 5, nullSrvs);

        if (needMotion) {
            st.ctx->PSSetShader(st.psCopy, nullptr, 0);
            c.mixB = 0.0f;
            st.ctx->OMSetRenderTargets(1, &st.prev.rtv, nullptr);
            st.ctx->PSSetShaderResources(0, 1, &st.srcCopy.srv);
            drawTri();
            st.ctx->PSSetShaderResources(0, 5, nullSrvs);
        }

        // Restore D3D11 state cleanly
        st.ctx->OMSetRenderTargets(4, oldRtvs, oldDsv);
        for (auto* r : oldRtvs) if (r) r->Release();
        if (oldDsv) oldDsv->Release();
        if (numVps > 0) st.ctx->RSSetViewports(numVps, oldVps);
        st.ctx->RSSetState(oldRs); if (oldRs) oldRs->Release();
        st.ctx->OMSetBlendState(oldBs, oldBlendF, oldMask); if (oldBs) oldBs->Release();
        st.ctx->OMSetDepthStencilState(oldDss, oldRef); if (oldDss) oldDss->Release();
        st.ctx->VSSetShader(oldVs, nullptr, 0); if (oldVs) oldVs->Release();
        st.ctx->PSSetShader(oldPs, nullptr, 0); if (oldPs) oldPs->Release();
        st.ctx->IASetInputLayout(oldIl); if (oldIl) oldIl->Release();
        st.ctx->IASetPrimitiveTopology(oldTopo);
        st.ctx->PSSetShaderResources(0, 5, oldSrvs);
        for (auto* s : oldSrvs) if (s) s->Release();
        st.ctx->PSSetSamplers(0, 1, oldSmps);
        if (oldSmps[0]) oldSmps[0]->Release();
        st.ctx->PSSetConstantBuffers(0, 1, oldCbs);
        if (oldCbs[0]) oldCbs[0]->Release();

        bbRtv->Release();
        backbuf->Release();
        st.failCode = 0;
        return true;
    }

    SRWLOCK m_lock{};
    std::unordered_map<uintptr_t, std::unique_ptr<DxgiSwapState>> m_states;
};

} // namespace vortex::payload
