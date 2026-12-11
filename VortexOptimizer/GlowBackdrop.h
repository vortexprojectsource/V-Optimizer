#pragma once
#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <vector>
#include <cmath>
#include <algorithm>

class GlowBackdrop {
public:
    static const int TEX_W = 160;
    static const int TEX_H = 120;

    ID2D1Bitmap* pBitmap = nullptr;
    std::vector<UINT32> pixelBuffer;
    float phase = 0.0f;

    GlowBackdrop() {
        pixelBuffer.resize(TEX_W * TEX_H, 0);
    }

    ~GlowBackdrop() {
        Discard();
    }

    void Discard() {
        if (pBitmap) {
            pBitmap->Release();
            pBitmap = nullptr;
        }
    }

    void Init(ID2D1RenderTarget* pRT) {
        if (pBitmap || !pRT) return;

        D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
        );

        pRT->CreateBitmap(D2D1::SizeU(TEX_W, TEX_H), props, &pBitmap);
    }

    void Update(float dt) {
        phase += dt * 1.5f;
    }

    void Render(ID2D1RenderTarget* pRT, const D2D1_RECT_F& destRect, D2D1_COLOR_F accentColor, float masterAlpha = 0.95f) {
        if (!pRT) return;
        if (!pBitmap) Init(pRT);
        if (!pBitmap) return;

        // Vivid flowing sinusoidal silk light waves (matching supreme_ui / gpu_effects aesthetic)
        float accR = accentColor.r;
        float accG = accentColor.g;
        float accB = accentColor.b;

        for (int y = 0; y < TEX_H; ++y) {
            float py = static_cast<float>(y) / static_cast<float>(TEX_H);
            
            // Vertical soft edge masking
            float fade = 1.0f;
            if (py < 0.10f) {
                float t = py / 0.10f;
                fade = t * t * (3.0f - 2.0f * t);
            } else if (py > 0.88f) {
                float t = (py - 0.88f) / 0.12f;
                fade = 1.0f - (t * t * (3.0f - 2.0f * t));
            }

            int rowOffset = y * TEX_W;

            for (int x = 0; x < TEX_W; ++x) {
                float px = static_cast<float>(x) / static_cast<float>(TEX_W);

                float light = 0.0f;
                for (int i = 0; i < 4; ++i) {
                    float n = static_cast<float>(i);
                    float bend = 0.08f * sinf(py * 4.6f + phase * 0.40f + n * 1.15f);
                    float axis = -0.26f + n * 0.36f + py * 0.42f + bend;
                    float d = px - axis;
                    float d2 = d * d;
                    // Dual exponential falloff for sharp core + broad ambient glow
                    light += 0.34f * expf(-d2 / 0.012f) + 0.22f * expf(-d2 / 0.0015f);
                }

                // Diagonal secondary light sweep ray
                float rayD = (px - 0.72f) + (py - 0.16f) * 0.44f + 0.06f * sinf(phase * 0.32f);
                float ray = 0.32f * expf(-(rayD * rayD) / 0.009f);

                // Harmonic ambient cross-flow
                float crossFlow = 0.06f * (0.5f + 0.5f * sinf(px * 5.2f - phase * 0.45f + py * 3.8f));

                float intensity = (light * 0.85f + ray + crossFlow) * fade * masterAlpha;
                if (intensity > 1.0f) intensity = 1.0f;
                if (intensity < 0.0f) intensity = 0.0f;

                // Dynamic chromatic harmonic: blends between Vibrant Violet (#8B5CF6) and Cyan (#52FFD8)
                float shift = 0.5f + 0.5f * sinf(phase * 0.35f + px * 2.2f);
                float rCh = accR * (0.80f + 0.35f * (1.0f - shift));
                float gCh = accG * (0.65f + 0.65f * shift);
                float bCh = accB * (0.85f + 0.30f * shift);

                // Output premultiplied BGRA for Direct2D
                BYTE a = static_cast<BYTE>(intensity * 255.0f);
                BYTE r = static_cast<BYTE>(std::min(1.0f, rCh * intensity) * 255.0f);
                BYTE g = static_cast<BYTE>(std::min(1.0f, gCh * intensity) * 255.0f);
                BYTE b = static_cast<BYTE>(std::min(1.0f, bCh * intensity) * 255.0f);

                pixelBuffer[rowOffset + x] = (a << 24) | (r << 16) | (g << 8) | b;
            }
        }

        D2D1_RECT_U srcRect = D2D1::RectU(0, 0, TEX_W, TEX_H);
        pBitmap->CopyFromMemory(&srcRect, pixelBuffer.data(), TEX_W * sizeof(UINT32));

        // Draw hardware-interpolated silk glow wave over client area
        pRT->DrawBitmap(pBitmap, destRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }
};
