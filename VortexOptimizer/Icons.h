#pragma once
#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <algorithm>

enum class IconType {
    None,
    Lightning,
    User,
    Lock,
    Key,
    Shield,
    Crosshair,
    Sliders,
    Cpu,
    Gpu,
    Ram,
    Debloat,
    Windows,
    Developer,
    Grid,
    Gear,
    Terminal,
    Checkmark,
    Close,
    Minimize,
    Home,
    Apps,
    Gamepad,
    Phone,
    Search,
    Trash,
    Refresh
};

class IconRenderer {
public:
    static void DrawIcon(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* brush, IconType type, const D2D1_RECT_F& rect, float strokeWidth = 1.8f) {
        if (!rt || !brush) return;
        float w = rect.right - rect.left;
        float h = rect.bottom - rect.top;
        float cx = rect.left + w * 0.5f;
        float cy = rect.top + h * 0.5f;

        ID2D1Factory* factory = nullptr;
        rt->GetFactory(&factory);
        if (!factory) return;

        // Custom stroke style with round caps and joins for ultra-smooth rendering
        ID2D1StrokeStyle* strokeStyle = nullptr;
        D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_SOLID, 0.0f
        );
        factory->CreateStrokeStyle(&sp, nullptr, 0, &strokeStyle);

        switch (type) {
            case IconType::Lightning: {
                ID2D1PathGeometry* geo = nullptr;
                if (SUCCEEDED(factory->CreatePathGeometry(&geo))) {
                    ID2D1GeometrySink* sink = nullptr;
                    if (SUCCEEDED(geo->Open(&sink))) {
                        sink->BeginFigure(D2D1::Point2F(cx + w * 0.12f, rect.top + 1.0f), D2D1_FIGURE_BEGIN_FILLED);
                        sink->AddLine(D2D1::Point2F(rect.left + w * 0.18f, cy + 0.5f));
                        sink->AddLine(D2D1::Point2F(cx + 0.5f, cy + 0.5f));
                        sink->AddLine(D2D1::Point2F(rect.left + w * 0.28f, rect.bottom - 1.0f));
                        sink->AddLine(D2D1::Point2F(rect.right - w * 0.18f, cy - 0.5f));
                        sink->AddLine(D2D1::Point2F(cx - 0.5f, cy - 0.5f));
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        sink->Release();
                        rt->FillGeometry(geo, brush);
                    }
                    geo->Release();
                }
                break;
            }

            case IconType::User: {
                // Head circle
                float r = h * 0.20f;
                float headY = rect.top + r + 1.5f;
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, headY), r, r), brush, strokeWidth, strokeStyle);

                // Body arc
                ID2D1PathGeometry* geo = nullptr;
                if (SUCCEEDED(factory->CreatePathGeometry(&geo))) {
                    ID2D1GeometrySink* sink = nullptr;
                    if (SUCCEEDED(geo->Open(&sink))) {
                        sink->BeginFigure(D2D1::Point2F(rect.left + w * 0.12f, rect.bottom - 1.0f), D2D1_FIGURE_BEGIN_HOLLOW);
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(rect.left + w * 0.16f, cy + h * 0.12f),
                            D2D1::Point2F(rect.right - w * 0.16f, cy + h * 0.12f),
                            D2D1::Point2F(rect.right - w * 0.12f, rect.bottom - 1.0f)
                        ));
                        sink->EndFigure(D2D1_FIGURE_END_OPEN);
                        sink->Close();
                        sink->Release();
                        rt->DrawGeometry(geo, brush, strokeWidth, strokeStyle);
                    }
                    geo->Release();
                }
                break;
            }

            case IconType::Lock: {
                // Shackle (clean half-circle / U-shape)
                float shackleW = w * 0.44f;
                float shackleH = h * 0.36f;
                D2D1_RECT_F sRect = D2D1::RectF(cx - shackleW * 0.5f, rect.top + 0.5f, cx + shackleW * 0.5f, rect.top + shackleH);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(sRect, shackleW * 0.5f, shackleW * 0.5f), brush, strokeWidth, strokeStyle);

                // Body (rounded box)
                float bodyTop = rect.top + h * 0.36f;
                D2D1_RECT_F bRect = D2D1::RectF(rect.left + w * 0.12f, bodyTop, rect.right - w * 0.12f, rect.bottom - 0.5f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(bRect, 3.5f, 3.5f), brush, strokeWidth, strokeStyle);

                // Keyhole
                float khY = bodyTop + (rect.bottom - bodyTop) * 0.45f;
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, khY), 1.6f, 1.6f), brush);
                rt->DrawLine(D2D1::Point2F(cx, khY), D2D1::Point2F(cx, khY + 3.5f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Key: {
                // Head ring
                float kr = h * 0.24f;
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rect.left + kr + 1.5f, cy), kr, kr), brush, strokeWidth, strokeStyle);
                // Shaft
                rt->DrawLine(D2D1::Point2F(rect.left + kr * 2.0f + 1.0f, cy), D2D1::Point2F(rect.right - 1.5f, cy), brush, strokeWidth, strokeStyle);
                // Teeth
                rt->DrawLine(D2D1::Point2F(rect.right - 6.0f, cy), D2D1::Point2F(rect.right - 6.0f, cy + h * 0.25f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.right - 2.0f, cy), D2D1::Point2F(rect.right - 2.0f, cy + h * 0.18f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Shield: {
                // Authentically shaped security shield with checkmark (NO wine glass!)
                ID2D1PathGeometry* geo = nullptr;
                if (SUCCEEDED(factory->CreatePathGeometry(&geo))) {
                    ID2D1GeometrySink* sink = nullptr;
                    if (SUCCEEDED(geo->Open(&sink))) {
                        float sTop = rect.top + 1.0f;
                        float sBottom = rect.bottom - 1.0f;
                        float sLeft = rect.left + 2.0f;
                        float sRight = rect.right - 2.0f;
                        float sMidY = cy + 1.0f;

                        sink->BeginFigure(D2D1::Point2F(cx, sTop), D2D1_FIGURE_BEGIN_HOLLOW);
                        sink->AddLine(D2D1::Point2F(sRight, sTop + 2.5f));
                        sink->AddLine(D2D1::Point2F(sRight, sMidY));
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(sRight, sMidY + (sBottom - sMidY) * 0.5f),
                            D2D1::Point2F(cx + 2.0f, sBottom - 1.0f),
                            D2D1::Point2F(cx, sBottom)
                        ));
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx - 2.0f, sBottom - 1.0f),
                            D2D1::Point2F(sLeft, sMidY + (sBottom - sMidY) * 0.5f),
                            D2D1::Point2F(sLeft, sMidY)
                        ));
                        sink->AddLine(D2D1::Point2F(sLeft, sTop + 2.5f));
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        sink->Release();
                        rt->DrawGeometry(geo, brush, strokeWidth, strokeStyle);
                    }
                    geo->Release();
                }

                // Checkmark inside shield
                rt->DrawLine(D2D1::Point2F(cx - w * 0.15f, cy + 0.5f), D2D1::Point2F(cx - w * 0.02f, cy + h * 0.15f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx - w * 0.02f, cy + h * 0.15f), D2D1::Point2F(cx + w * 0.20f, cy - h * 0.10f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Crosshair: {
                float r = std::min(w, h) * 0.38f;
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx, rect.top + 0.5f), D2D1::Point2F(cx, cy - r * 0.35f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx, cy + r * 0.35f), D2D1::Point2F(cx, rect.bottom - 0.5f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.left + 0.5f, cy), D2D1::Point2F(cx - r * 0.35f, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx + r * 0.35f, cy), D2D1::Point2F(rect.right - 0.5f, cy), brush, strokeWidth, strokeStyle);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 1.6f, 1.6f), brush);
                break;
            }

            case IconType::Sliders: {
                float y1 = rect.top + h * 0.25f;
                float y2 = cy;
                float y3 = rect.bottom - h * 0.25f;
                // Track lines
                rt->DrawLine(D2D1::Point2F(rect.left + 1.5f, y1), D2D1::Point2F(rect.right - 1.5f, y1), brush, strokeWidth * 0.85f, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.left + 1.5f, y2), D2D1::Point2F(rect.right - 1.5f, y2), brush, strokeWidth * 0.85f, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.left + 1.5f, y3), D2D1::Point2F(rect.right - 1.5f, y3), brush, strokeWidth * 0.85f, strokeStyle);
                // Knobs
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rect.left + w * 0.30f, y1), 2.2f, 2.2f), brush);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rect.left + w * 0.72f, y2), 2.2f, 2.2f), brush);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rect.left + w * 0.45f, y3), 2.2f, 2.2f), brush);
                break;
            }

            case IconType::Cpu: {
                // Central square
                D2D1_RECT_F core = D2D1::RectF(rect.left + w * 0.22f, rect.top + h * 0.22f, rect.right - w * 0.22f, rect.bottom - h * 0.22f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(core, 2.0f, 2.0f), brush, strokeWidth, strokeStyle);
                // Center chip die
                D2D1_RECT_F die = D2D1::RectF(cx - 2.5f, cy - 2.5f, cx + 2.5f, cy + 2.5f);
                rt->FillRoundedRectangle(D2D1::RoundedRect(die, 1.0f, 1.0f), brush);

                // Pins
                float pinW = (core.right - core.left);
                for (int i = 0; i < 3; ++i) {
                    float px = core.left + pinW * (i + 1) * 0.25f;
                    rt->DrawLine(D2D1::Point2F(px, rect.top + 0.5f), D2D1::Point2F(px, core.top), brush, strokeWidth * 0.85f, strokeStyle);
                    rt->DrawLine(D2D1::Point2F(px, core.bottom), D2D1::Point2F(px, rect.bottom - 0.5f), brush, strokeWidth * 0.85f, strokeStyle);

                    float py = core.top + (core.bottom - core.top) * (i + 1) * 0.25f;
                    rt->DrawLine(D2D1::Point2F(rect.left + 0.5f, py), D2D1::Point2F(core.left, py), brush, strokeWidth * 0.85f, strokeStyle);
                    rt->DrawLine(D2D1::Point2F(core.right, py), D2D1::Point2F(rect.right - 0.5f, py), brush, strokeWidth * 0.85f, strokeStyle);
                }
                break;
            }

            case IconType::Gpu: {
                // Dual fan graphics card body
                D2D1_RECT_F card = D2D1::RectF(rect.left + 1.0f, rect.top + h * 0.16f, rect.right - 1.0f, rect.bottom - h * 0.22f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(card, 3.0f, 3.0f), brush, strokeWidth, strokeStyle);

                // Fan 1 & Fan 2
                float fanR = (card.bottom - card.top) * 0.32f;
                float cyFan = card.top + (card.bottom - card.top) * 0.5f;
                float cx1 = card.left + (card.right - card.left) * 0.32f;
                float cx2 = card.left + (card.right - card.left) * 0.68f;

                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx1, cyFan), fanR, fanR), brush, strokeWidth * 0.8f, strokeStyle);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx1, cyFan), 1.2f, 1.2f), brush);

                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx2, cyFan), fanR, fanR), brush, strokeWidth * 0.8f, strokeStyle);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx2, cyFan), 1.2f, 1.2f), brush);

                // PCIe connector notch
                rt->DrawLine(D2D1::Point2F(card.left + w * 0.25f, card.bottom), D2D1::Point2F(card.left + w * 0.65f, card.bottom), brush, strokeWidth * 1.5f);
                break;
            }

            case IconType::Ram: {
                // Memory stick
                D2D1_RECT_F stick = D2D1::RectF(rect.left + 1.0f, rect.top + h * 0.22f, rect.right - 1.0f, rect.bottom - h * 0.22f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(stick, 2.5f, 2.5f), brush, strokeWidth, strokeStyle);

                // 3 distinct RAM chip modules
                float chipW = (stick.right - stick.left) * 0.20f;
                float chipH = (stick.bottom - stick.top) * 0.48f;
                float chipTop = stick.top + 2.5f;
                for (int i = 0; i < 3; ++i) {
                    float chipLeft = stick.left + 3.0f + i * (chipW + 2.2f);
                    D2D1_RECT_F chRect = D2D1::RectF(chipLeft, chipTop, chipLeft + chipW, chipTop + chipH);
                    rt->FillRoundedRectangle(D2D1::RoundedRect(chRect, 1.0f, 1.0f), brush);
                }
                // Contact notch
                rt->DrawLine(D2D1::Point2F(cx - 1.5f, stick.bottom), D2D1::Point2F(cx + 1.5f, stick.bottom), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Debloat: {
                // Magic cleanup sparkles / wand
                // Main 4-pointed star
                float starR = std::min(w, h) * 0.36f;
                float sx = cx + 1.0f, sy = cy - 1.0f;
                ID2D1PathGeometry* geo = nullptr;
                if (SUCCEEDED(factory->CreatePathGeometry(&geo))) {
                    ID2D1GeometrySink* sink = nullptr;
                    if (SUCCEEDED(geo->Open(&sink))) {
                        sink->BeginFigure(D2D1::Point2F(sx, sy - starR), D2D1_FIGURE_BEGIN_FILLED);
                        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(sx, sy - starR * 0.2f), D2D1::Point2F(sx + starR * 0.2f, sy), D2D1::Point2F(sx + starR, sy)));
                        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(sx + starR * 0.2f, sy), D2D1::Point2F(sx, sy + starR * 0.2f), D2D1::Point2F(sx, sy + starR)));
                        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(sx, sy + starR * 0.2f), D2D1::Point2F(sx - starR * 0.2f, sy), D2D1::Point2F(sx - starR, sy)));
                        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(sx - starR * 0.2f, sy), D2D1::Point2F(sx, sy - starR * 0.2f), D2D1::Point2F(sx, sy - starR)));
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        sink->Release();
                        rt->FillGeometry(geo, brush);
                    }
                    geo->Release();
                }
                // Small satellite sparkle
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rect.left + w * 0.25f, rect.bottom - h * 0.25f), 1.8f, 1.8f), brush);
                break;
            }

            case IconType::Windows: {
                // Modern 4-quadrant logo with 2px gap and rounded corners
                float gap = 2.0f;
                float x1 = rect.left + 1.5f, x2 = cx - gap * 0.5f, x3 = cx + gap * 0.5f, x4 = rect.right - 1.5f;
                float y1 = rect.top + 1.5f, y2 = cy - gap * 0.5f, y3 = cy + gap * 0.5f, y4 = rect.bottom - 1.5f;
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1, y1, x2, y2), 1.5f, 1.5f), brush);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x3, y1, x4, y2), 1.5f, 1.5f), brush);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1, y3, x2, y4), 1.5f, 1.5f), brush);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x3, y3, x4, y4), 1.5f, 1.5f), brush);
                break;
            }

            case IconType::Developer: {
                // Code tag brackets < / >
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.32f, rect.top + h * 0.22f), D2D1::Point2F(rect.left + w * 0.12f, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.12f, cy), D2D1::Point2F(rect.left + w * 0.32f, rect.bottom - h * 0.22f), brush, strokeWidth, strokeStyle);

                rt->DrawLine(D2D1::Point2F(rect.right - w * 0.32f, rect.top + h * 0.22f), D2D1::Point2F(rect.right - w * 0.12f, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.right - w * 0.12f, cy), D2D1::Point2F(rect.right - w * 0.32f, rect.bottom - h * 0.22f), brush, strokeWidth, strokeStyle);

                rt->DrawLine(D2D1::Point2F(cx + 2.5f, rect.top + h * 0.18f), D2D1::Point2F(cx - 2.5f, rect.bottom - h * 0.18f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Grid: {
                // 4 small rounded squares (Overview icon)
                float s = w * 0.32f;
                float gap = w * 0.14f;
                float x1 = cx - gap * 0.5f - s;
                float x2 = cx + gap * 0.5f;
                float y1 = cy - gap * 0.5f - s;
                float y2 = cy + gap * 0.5f;
                rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1, y1, x1 + s, y1 + s), 1.5f, 1.5f), brush, strokeWidth, strokeStyle);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x2, y1, x2 + s, y1 + s), 1.5f, 1.5f), brush, strokeWidth, strokeStyle);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1, y2, x1 + s, y2 + s), 1.5f, 1.5f), brush, strokeWidth, strokeStyle);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x2, y2, x2 + s, y2 + s), 1.5f, 1.5f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Gear: {
                // Outer circle
                float rOut = std::min(w, h) * 0.36f;
                float rIn = rOut * 0.45f;
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rOut, rOut), brush, strokeWidth, strokeStyle);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rIn, rIn), brush);
                // 4 gear teeth
                for (int i = 0; i < 4; ++i) {
                    float ang = i * 3.14159f / 2.0f;
                    float tx1 = cx + (rOut - 1.0f) * cosf(ang);
                    float ty1 = cy + (rOut - 1.0f) * sinf(ang);
                    float tx2 = cx + (rOut + 2.5f) * cosf(ang);
                    float ty2 = cy + (rOut + 2.5f) * sinf(ang);
                    rt->DrawLine(D2D1::Point2F(tx1, ty1), D2D1::Point2F(tx2, ty2), brush, strokeWidth * 1.5f, strokeStyle);
                }
                break;
            }

            case IconType::Terminal: {
                // Prompt chevron >_
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.15f, rect.top + h * 0.25f), D2D1::Point2F(cx - 1.0f, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx - 1.0f, cy), D2D1::Point2F(rect.left + w * 0.15f, rect.bottom - h * 0.25f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx + 2.0f, rect.bottom - h * 0.25f), D2D1::Point2F(rect.right - w * 0.15f, rect.bottom - h * 0.25f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Checkmark: {
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.18f, cy + h * 0.04f), D2D1::Point2F(cx - w * 0.05f, rect.bottom - h * 0.22f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx - w * 0.05f, rect.bottom - h * 0.22f), D2D1::Point2F(rect.right - w * 0.18f, rect.top + h * 0.22f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Close: {
                rt->DrawLine(D2D1::Point2F(rect.left + 3.5f, rect.top + 3.5f), D2D1::Point2F(rect.right - 3.5f, rect.bottom - 3.5f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.right - 3.5f, rect.top + 3.5f), D2D1::Point2F(rect.left + 3.5f, rect.bottom - 3.5f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Minimize: {
                rt->DrawLine(D2D1::Point2F(rect.left + 3.0f, cy), D2D1::Point2F(rect.right - 3.0f, cy), brush, strokeWidth, strokeStyle);
                break;
            }
            case IconType::Home: {
                // Roof
                rt->DrawLine(D2D1::Point2F(cx, rect.top + 1.0f), D2D1::Point2F(rect.left + 1.0f, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx, rect.top + 1.0f), D2D1::Point2F(rect.right - 1.0f, cy), brush, strokeWidth, strokeStyle);
                // Walls
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.22f, cy), D2D1::Point2F(rect.left + w * 0.22f, rect.bottom - 1.0f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.right - w * 0.22f, cy), D2D1::Point2F(rect.right - w * 0.22f, rect.bottom - 1.0f), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.22f, rect.bottom - 1.0f), D2D1::Point2F(rect.right - w * 0.22f, rect.bottom - 1.0f), brush, strokeWidth, strokeStyle);
                // Door
                rt->DrawLine(D2D1::Point2F(cx, rect.bottom - h * 0.35f), D2D1::Point2F(cx, rect.bottom - 1.0f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Apps: {
                // 4 modern pill rounded squares
                float s = w * 0.32f;
                float gap = w * 0.16f;
                float x1 = cx - gap * 0.5f - s;
                float x2 = cx + gap * 0.5f;
                float y1 = cy - gap * 0.5f - s;
                float y2 = cy + gap * 0.5f;
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1, y1, x1 + s, y1 + s), 2.0f, 2.0f), brush);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x2, y1, x2 + s, y1 + s), 2.0f, 2.0f), brush);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1, y2, x1 + s, y2 + s), 2.0f, 2.0f), brush);
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x2, y2, x2 + s, y2 + s), 2.0f, 2.0f), brush);
                break;
            }

            case IconType::Gamepad: {
                // Gamepad body
                D2D1_RECT_F body = D2D1::RectF(rect.left + 1.0f, rect.top + h * 0.18f, rect.right - 1.0f, rect.bottom - h * 0.18f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(body, (body.bottom - body.top) * 0.45f, (body.bottom - body.top) * 0.45f), brush, strokeWidth, strokeStyle);
                // D-pad cross on left
                float dpx = rect.left + w * 0.30f;
                rt->DrawLine(D2D1::Point2F(dpx - 3.0f, cy), D2D1::Point2F(dpx + 3.0f, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(dpx, cy - 3.0f), D2D1::Point2F(dpx, cy + 3.0f), brush, strokeWidth, strokeStyle);
                // Action buttons on right
                float abx = rect.right - w * 0.30f;
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(abx - 2.5f, cy), 1.2f, 1.2f), brush);
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(abx + 2.5f, cy), 1.2f, 1.2f), brush);
                break;
            }

            case IconType::Phone: {
                // Phone / Emulator device body
                D2D1_RECT_F phone = D2D1::RectF(cx - w * 0.30f, rect.top + 1.0f, cx + w * 0.30f, rect.bottom - 1.0f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(phone, 3.0f, 3.0f), brush, strokeWidth, strokeStyle);
                // Home button line or screen notch
                rt->DrawLine(D2D1::Point2F(cx - 2.5f, phone.bottom - 3.0f), D2D1::Point2F(cx + 2.5f, phone.bottom - 3.0f), brush, strokeWidth * 0.8f, strokeStyle);
                break;
            }

            case IconType::Search: {
                // Magnifying glass
                float r = std::min(w, h) * 0.28f;
                float sx = cx - 1.5f, sy = cy - 1.5f;
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(sx, sy), r, r), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(sx + r * 0.707f, sy + r * 0.707f), D2D1::Point2F(rect.right - 1.0f, rect.bottom - 1.0f), brush, strokeWidth * 1.2f, strokeStyle);
                break;
            }

            case IconType::Trash: {
                // Bin body
                D2D1_RECT_F bin = D2D1::RectF(cx - w * 0.28f, rect.top + h * 0.30f, cx + w * 0.28f, rect.bottom - 1.0f);
                rt->DrawRoundedRectangle(D2D1::RoundedRect(bin, 2.0f, 2.0f), brush, strokeWidth, strokeStyle);
                // Lid line
                rt->DrawLine(D2D1::Point2F(rect.left + w * 0.15f, bin.top), D2D1::Point2F(rect.right - w * 0.15f, bin.top), brush, strokeWidth, strokeStyle);
                // Lid handle
                rt->DrawLine(D2D1::Point2F(cx - 2.5f, rect.top + 1.5f), D2D1::Point2F(cx + 2.5f, rect.top + 1.5f), brush, strokeWidth, strokeStyle);
                break;
            }

            case IconType::Refresh: {
                // Circular arrows
                float r = std::min(w, h) * 0.34f;
                rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), brush, strokeWidth, strokeStyle);
                // Arrow tip
                rt->DrawLine(D2D1::Point2F(cx + r - 3.0f, cy - 3.0f), D2D1::Point2F(cx + r, cy), brush, strokeWidth, strokeStyle);
                rt->DrawLine(D2D1::Point2F(cx + r + 3.0f, cy - 3.0f), D2D1::Point2F(cx + r, cy), brush, strokeWidth, strokeStyle);
                break;
            }

            default:
                break;
        }

        if (strokeStyle) strokeStyle->Release();
    }
};
