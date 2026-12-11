#pragma once
#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <shlwapi.h>
#include <string>
#include "Theme.h"
#include "LogoData.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "shlwapi.lib")

class D2DContext {
public:
    ID2D1Factory* pD2DFactory = nullptr;
    IDWriteFactory* pDWriteFactory = nullptr;
    IWICImagingFactory* pWICFactory = nullptr;
    ID2D1HwndRenderTarget* pRenderTarget = nullptr;

    // DirectWrite Text Formats
    IDWriteTextFormat* pTextTitle = nullptr;
    IDWriteTextFormat* pTextHeader = nullptr;
    IDWriteTextFormat* pTextBody = nullptr;
    IDWriteTextFormat* pTextSmall = nullptr;
    IDWriteTextFormat* pTextMono = nullptr;
    IDWriteTextFormat* pTextBadge = nullptr;

    // Solid Brush
    ID2D1SolidColorBrush* pBrush = nullptr;

    // Cached Logo Bitmap
    ID2D1Bitmap* pLogoBitmap = nullptr;

    D2DContext() {}

    ~D2DContext() {
        DiscardDeviceResources();
        if (pTextTitle) pTextTitle->Release();
        if (pTextHeader) pTextHeader->Release();
        if (pTextBody) pTextBody->Release();
        if (pTextSmall) pTextSmall->Release();
        if (pTextMono) pTextMono->Release();
        if (pTextBadge) pTextBadge->Release();
        if (pDWriteFactory) pDWriteFactory->Release();
        if (pWICFactory) pWICFactory->Release();
        if (pD2DFactory) pD2DFactory->Release();
    }

    HRESULT Initialize() {
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &pD2DFactory);
        if (FAILED(hr)) return hr;

        hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&pDWriteFactory));
        if (FAILED(hr)) return hr;

        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pWICFactory));

        const WCHAR* fontPrimary = L"Segoe UI";
        IDWriteFontCollection* pFontCollection = nullptr;
        if (SUCCEEDED(pDWriteFactory->GetSystemFontCollection(&pFontCollection, FALSE)) && pFontCollection) {
            UINT32 fontIdx = 0;
            BOOL fontFound = FALSE;
            if (SUCCEEDED(pFontCollection->FindFamilyName(L"SF Pro Display", &fontIdx, &fontFound)) && fontFound) {
                fontPrimary = L"SF Pro Display";
            } else if (SUCCEEDED(pFontCollection->FindFamilyName(L"Inter", &fontIdx, &fontFound)) && fontFound) {
                fontPrimary = L"Inter";
            } else if (SUCCEEDED(pFontCollection->FindFamilyName(L"Segoe UI Variable Text", &fontIdx, &fontFound)) && fontFound) {
                fontPrimary = L"Segoe UI Variable Text";
            }
            pFontCollection->Release();
        }

        pDWriteFactory->CreateTextFormat(
            fontPrimary, nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            13.5f, L"en-us", &pTextTitle
        );
        pDWriteFactory->CreateTextFormat(
            fontPrimary, nullptr, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            11.5f, L"en-us", &pTextHeader
        );
        pDWriteFactory->CreateTextFormat(
            fontPrimary, nullptr, DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            10.5f, L"en-us", &pTextBody
        );
        pDWriteFactory->CreateTextFormat(
            fontPrimary, nullptr, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            9.0f, L"en-us", &pTextSmall
        );
        pDWriteFactory->CreateTextFormat(
            L"Consolas", nullptr, DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            9.5f, L"en-us", &pTextMono
        );
        pDWriteFactory->CreateTextFormat(
            fontPrimary, nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            8.5f, L"en-us", &pTextBadge
        );

        return S_OK;
    }

    HRESULT CreateDeviceResources(HWND hWnd) {
        if (pRenderTarget) return S_OK;

        RECT rc;
        GetClientRect(hWnd, &rc);
        D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);

        HRESULT hr = pD2DFactory->CreateHwndRenderTarget(
            D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
            ),
            D2D1::HwndRenderTargetProperties(hWnd, size, D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS),
            &pRenderTarget
        );
        if (FAILED(hr)) return hr;

        pRenderTarget->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        // Grayscale antialiasing produces crisp typography without chromatic aberration/color fringing
        pRenderTarget->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &pBrush);

        LoadEmbeddedLogo();

        return S_OK;
    }

    void DiscardDeviceResources() {
        if (pLogoBitmap) { pLogoBitmap->Release(); pLogoBitmap = nullptr; }
        if (pBrush) { pBrush->Release(); pBrush = nullptr; }
        if (pRenderTarget) { pRenderTarget->Release(); pRenderTarget = nullptr; }
    }

    void Resize(UINT width, UINT height) {
        if (pRenderTarget) {
            pRenderTarget->Resize(D2D1::SizeU(width, height));
        }
    }

    ID2D1Bitmap* LoadBitmapFromMemory(const unsigned char* pData, UINT size) {
        if (!pWICFactory || !pRenderTarget || !pData || size == 0) return nullptr;

        IStream* pStream = SHCreateMemStream(pData, size);
        if (!pStream) return nullptr;

        IWICBitmapDecoder* pDecoder = nullptr;
        ID2D1Bitmap* pBitmap = nullptr;
        if (SUCCEEDED(pWICFactory->CreateDecoderFromStream(pStream, nullptr, WICDecodeMetadataCacheOnLoad, &pDecoder))) {
            IWICBitmapFrameDecode* pFrame = nullptr;
            if (SUCCEEDED(pDecoder->GetFrame(0, &pFrame))) {
                IWICFormatConverter* pConverter = nullptr;
                if (SUCCEEDED(pWICFactory->CreateFormatConverter(&pConverter))) {
                    if (SUCCEEDED(pConverter->Initialize(pFrame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeMedianCut))) {
                        pRenderTarget->CreateBitmapFromWicBitmap(pConverter, nullptr, &pBitmap);
                    }
                    pConverter->Release();
                }
                pFrame->Release();
            }
            pDecoder->Release();
        }
        pStream->Release();
        return pBitmap;
    }

    ID2D1Bitmap* LoadBitmapFromFile(const std::wstring& filePath) {
        if (!pWICFactory || !pRenderTarget) return nullptr;

        IWICBitmapDecoder* pDecoder = nullptr;
        if (FAILED(pWICFactory->CreateDecoderFromFilename(filePath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &pDecoder))) {
            return nullptr;
        }

        IWICBitmapFrameDecode* pFrame = nullptr;
        ID2D1Bitmap* pBitmap = nullptr;
        if (SUCCEEDED(pDecoder->GetFrame(0, &pFrame))) {
            IWICFormatConverter* pConverter = nullptr;
            if (SUCCEEDED(pWICFactory->CreateFormatConverter(&pConverter))) {
                if (SUCCEEDED(pConverter->Initialize(pFrame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeMedianCut))) {
                    pRenderTarget->CreateBitmapFromWicBitmap(pConverter, nullptr, &pBitmap);
                }
                pConverter->Release();
            }
            pFrame->Release();
        }
        pDecoder->Release();
        return pBitmap;
    }

    void LoadEmbeddedLogo() {
        if (!pLogoBitmap) {
            pLogoBitmap = LoadBitmapFromMemory(g_LogoPngData, g_LogoPngSize);
        }
    }

    void FillRoundedRect(const D2D1_RECT_F& rect, float radius, UINT32 hex, float alpha = 1.0f) {
        if (!pRenderTarget || !pBrush) return;
        pBrush->SetColor(VortexTheme::Color(hex, alpha));
        pRenderTarget->FillRoundedRectangle(D2D1::RoundedRect(rect, radius, radius), pBrush);
    }

    void DrawRoundedRect(const D2D1_RECT_F& rect, float radius, UINT32 hex, float strokeWidth = 1.0f, float alpha = 1.0f) {
        if (!pRenderTarget || !pBrush) return;
        pBrush->SetColor(VortexTheme::Color(hex, alpha));
        pRenderTarget->DrawRoundedRectangle(D2D1::RoundedRect(rect, radius, radius), pBrush, strokeWidth);
    }

    void DrawTextSimple(const std::wstring& text, const D2D1_RECT_F& rect, IDWriteTextFormat* format, UINT32 hex, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT vAlign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER, float alpha = 1.0f) {
        if (!pRenderTarget || !pBrush || !format) return;
        format->SetTextAlignment(align);
        format->SetParagraphAlignment(vAlign);
        pBrush->SetColor(VortexTheme::Color(hex, alpha));
        pRenderTarget->DrawText(text.c_str(), static_cast<UINT32>(text.length()), format, rect, pBrush);
    }
};
