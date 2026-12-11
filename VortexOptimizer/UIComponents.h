#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include "D2DContext.h"
#include "Icons.h"
#include "Animation.h"
#include "Theme.h"

// -------------------------------------------------------------
// UI BUTTON (SILKY SPRING MICRO-ANIMATIONS, TACTILE FEEDBACK)
// -------------------------------------------------------------
enum class ButtonStyle {
    PrimaryPurple,
    SecondaryDark,
    Outline
};

class UiButton {
public:
    std::wstring text;
    D2D1_RECT_F rect = { 0, 0, 0, 0 };
    ButtonStyle style = ButtonStyle::PrimaryPurple;
    bool isHovered = false;
    bool isPressed = false;
    AnimFloat hoverAnim = AnimFloat(0.0f, 18.0f);
    AnimFloat pressAnim = AnimFloat(0.0f, 26.0f);
    std::function<void()> onClick;

    UiButton(const std::wstring& txt = L"", ButtonStyle st = ButtonStyle::PrimaryPurple)
        : text(txt), style(st) {}

    bool Update(float dt) {
        hoverAnim.target = isHovered ? 1.0f : 0.0f;
        pressAnim.target = isPressed ? 1.0f : 0.0f;
        bool a1 = hoverAnim.Update(dt);
        bool a2 = pressAnim.Update(dt);
        return a1 || a2;
    }

    bool HitTest(float x, float y) const {
        return x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom;
    }

    void OnMouseMove(float x, float y) {
        isHovered = HitTest(x, y);
    }

    void OnMouseDown(float x, float y) {
        if (HitTest(x, y)) isPressed = true;
    }

    void OnMouseUp(float x, float y) {
        if (isPressed && HitTest(x, y)) {
            isPressed = false;
            if (onClick) onClick();
        } else {
            isPressed = false;
        }
    }

    void Draw(D2DContext& ctx) {
        float dy = pressAnim.current * 1.0f; // Subtle 1px physical press depression
        D2D1_RECT_F drawRect = D2D1::RectF(rect.left, rect.top + dy, rect.right, rect.bottom + dy);

        if (style == ButtonStyle::PrimaryPurple) {
            // Elegant Violet Gradient blend
            UINT32 bgNormal = 0x6D28D9;
            UINT32 bgHover  = 0x7C3AED;
            UINT32 bgPress  = 0x5B21B6;
            UINT32 bg = VortexTheme::LerpColor(bgNormal, isPressed ? bgPress : bgHover, hoverAnim.current);

            UINT32 borderNormal = 0x8B5CF6;
            UINT32 borderHover  = 0xC4B5FD;
            UINT32 border = VortexTheme::LerpColor(borderNormal, borderHover, hoverAnim.current);

            // Subtle outer ambient halo when hovered
            if (hoverAnim.current > 0.02f) {
                D2D1_RECT_F glowRect = D2D1::RectF(drawRect.left - 2.0f, drawRect.top - 2.0f, drawRect.right + 2.0f, drawRect.bottom + 2.0f);
                ctx.DrawRoundedRect(glowRect, 8.0f, 0x8B5CF6, 1.5f, 0.28f * hoverAnim.current);
            }

            ctx.FillRoundedRect(drawRect, 6.0f, bg, 1.0f);
            ctx.DrawRoundedRect(drawRect, 6.0f, border, 1.0f, 1.0f);
            ctx.DrawTextSimple(text, drawRect, ctx.pTextHeader, 0xFFFFFF, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        else if (style == ButtonStyle::SecondaryDark) {
            UINT32 bgNormal = 0x161322;
            UINT32 bgHover  = 0x251C38;
            UINT32 bgPress  = 0x120F1D;
            UINT32 bg = VortexTheme::LerpColor(bgNormal, isPressed ? bgPress : bgHover, hoverAnim.current);

            UINT32 borderNormal = 0x362C4E;
            UINT32 borderHover  = 0x8B5CF6;
            UINT32 border = VortexTheme::LerpColor(borderNormal, borderHover, hoverAnim.current);

            UINT32 textNormal = 0xA1A1AA;
            UINT32 textHover  = 0xFFFFFF;
            UINT32 textColor = VortexTheme::LerpColor(textNormal, textHover, hoverAnim.current);

            if (hoverAnim.current > 0.02f) {
                D2D1_RECT_F glowRect = D2D1::RectF(drawRect.left - 1.5f, drawRect.top - 1.5f, drawRect.right + 1.5f, drawRect.bottom + 1.5f);
                ctx.DrawRoundedRect(glowRect, 7.5f, 0x8B5CF6, 1.0f, 0.20f * hoverAnim.current);
            }

            ctx.FillRoundedRect(drawRect, 6.0f, bg, 1.0f);
            ctx.DrawRoundedRect(drawRect, 6.0f, border, 1.0f, 1.0f);
            ctx.DrawTextSimple(text, drawRect, ctx.pTextBody, textColor, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        else if (style == ButtonStyle::Outline) {
            UINT32 bg = 0x221D32;
            if (hoverAnim.current > 0.01f) {
                ctx.FillRoundedRect(drawRect, 6.0f, bg, 0.60f * hoverAnim.current);
            }
            UINT32 border = VortexTheme::LerpColor(0x423658, VortexTheme::AccentPurpleHex, hoverAnim.current);
            UINT32 textColor = VortexTheme::LerpColor(VortexTheme::TextSecondaryHex, 0xE9D5FF, hoverAnim.current);
            ctx.DrawRoundedRect(drawRect, 6.0f, border, 1.0f, 1.0f);
            ctx.DrawTextSimple(text, drawRect, ctx.pTextBody, textColor, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }
};

// -------------------------------------------------------------
// UI SLIDING TAB CONTROL (LOGIN / REGISTER WITH SMOOTH GLIDE)
// -------------------------------------------------------------
class UiTabSelector {
public:
    std::vector<std::wstring> tabs;
    int selectedIndex = 0;
    D2D1_RECT_F rect = { 0, 0, 0, 0 };
    AnimFloat indicatorX = AnimFloat(0.0f, 18.0f);
    AnimFloat indicatorW = AnimFloat(0.0f, 18.0f);
    std::vector<AnimFloat> tabHovers;
    std::function<void(int)> onTabChanged;

    void SetTabs(const std::vector<std::wstring>& list) {
        tabs = list;
        tabHovers.clear();
        for (size_t i = 0; i < tabs.size(); ++i) {
            tabHovers.emplace_back(0.0f, 18.0f);
        }
    }

    void SetSelected(int idx) {
        if (idx >= 0 && idx < static_cast<int>(tabs.size())) {
            selectedIndex = idx;
            UpdateTargetLayout();
            if (onTabChanged) onTabChanged(idx);
        }
    }

    void UpdateTargetLayout() {
        if (tabs.empty()) return;
        float tabW = (rect.right - rect.left) / static_cast<float>(tabs.size());
        float pad = tabW * 0.22f;
        indicatorX.target = rect.left + selectedIndex * tabW + pad;
        indicatorW.target = tabW - pad * 2.0f;
    }

    bool Update(float dt) {
        bool anim = indicatorX.Update(dt);
        anim |= indicatorW.Update(dt);
        for (auto& h : tabHovers) {
            anim |= h.Update(dt);
        }
        return anim;
    }

    void OnMouseMove(float x, float y) {
        if (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom && !tabs.empty()) {
            float tabW = (rect.right - rect.left) / static_cast<float>(tabs.size());
            int idx = static_cast<int>((x - rect.left) / tabW);
            for (size_t i = 0; i < tabHovers.size(); ++i) {
                tabHovers[i].target = (static_cast<int>(i) == idx) ? 1.0f : 0.0f;
            }
        } else {
            for (auto& h : tabHovers) h.target = 0.0f;
        }
    }

    void OnMouseDown(float x, float y) {
        if (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom && !tabs.empty()) {
            float tabW = (rect.right - rect.left) / static_cast<float>(tabs.size());
            int idx = static_cast<int>((x - rect.left) / tabW);
            if (idx >= 0 && idx < static_cast<int>(tabs.size())) {
                SetSelected(idx);
            }
        }
    }

    void Draw(D2DContext& ctx) {
        if (tabs.empty()) return;
        float tabW = (rect.right - rect.left) / static_cast<float>(tabs.size());

        for (size_t i = 0; i < tabs.size(); ++i) {
            D2D1_RECT_F tRect = D2D1::RectF(rect.left + i * tabW, rect.top, rect.left + (i + 1) * tabW, rect.bottom - 4.0f);
            bool isCurrent = (static_cast<int>(i) == selectedIndex);
            float hVal = (i < tabHovers.size()) ? tabHovers[i].current : 0.0f;

            UINT32 cBase = isCurrent ? 0xFFFFFF : VortexTheme::TextMutedHex;
            UINT32 cTarget = isCurrent ? 0xFFFFFF : 0xE4E4E7;
            UINT32 color = VortexTheme::LerpColor(cBase, cTarget, hVal);

            ctx.DrawTextSimple(tabs[i], tRect, isCurrent ? ctx.pTextHeader : ctx.pTextBody, color, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        // Active glowing line indicator with soft aura
        float lineY = rect.bottom - 2.0f;
        float indX = indicatorX.current;
        float indW = indicatorW.current;
        D2D1_RECT_F lineRect = D2D1::RectF(indX, lineY, indX + indW, lineY + 2.0f);
        D2D1_RECT_F glowLine = D2D1::RectF(indX - 2.0f, lineY - 1.0f, indX + indW + 2.0f, lineY + 3.0f);

        ctx.FillRoundedRect(glowLine, 1.5f, VortexTheme::AccentPurpleHex, 0.35f);
        ctx.FillRoundedRect(lineRect, 1.0f, 0xC4B5FD, 1.0f);
    }
};

// -------------------------------------------------------------
// UI TEXT BOX (CRISP DARK INPUT WITH SMOOTH FOCUS GLOW)
// -------------------------------------------------------------
class UiTextBox {
public:
    std::wstring text;
    std::wstring placeholder;
    bool isPassword = false;
    IconType leadingIcon = IconType::None;
    D2D1_RECT_F rect = { 0, 0, 0, 0 };
    bool isFocused = false;
    AnimFloat focusAnim = AnimFloat(0.0f, 18.0f);
    float caretTimer = 0.0f;
    bool showCaret = false;

    UiTextBox(const std::wstring& ph = L"", bool pw = false, IconType ic = IconType::None)
        : placeholder(ph), isPassword(pw), leadingIcon(ic) {}

    bool Update(float dt) {
        focusAnim.target = isFocused ? 1.0f : 0.0f;
        bool a = focusAnim.Update(dt);

        if (isFocused) {
            caretTimer += dt;
            if (caretTimer >= 0.5f) {
                caretTimer = 0.0f;
                showCaret = !showCaret;
            }
            a = true;
        } else {
            showCaret = false;
        }
        return a;
    }

    bool HitTest(float x, float y) const {
        return x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom;
    }

    void OnMouseMove(float x, float y) {
        // Can be used for cursor shape or hover ring
    }

    void OnMouseDown(float x, float y) {
        isFocused = HitTest(x, y);
        if (isFocused) {
            caretTimer = 0.0f;
            showCaret = true;
        }
    }

    void OnChar(WCHAR ch) {
        if (!isFocused) return;
        if (ch == VK_BACK) {
            if (!text.empty()) text.pop_back();
        } else if (ch >= 32 && ch <= 126) {
            if (text.length() < 64) text.push_back(ch);
        }
    }

    void Draw(D2DContext& ctx) {
        // Translucent dark background
        ctx.FillRoundedRect(rect, 6.0f, 0x141022, 0.45f);

        // Smooth focus ring transition
        UINT32 bColor = VortexTheme::LerpColor(0x382C50, VortexTheme::BorderFocusedHex, focusAnim.current);
        float bAlpha = 0.60f + 0.35f * focusAnim.current;
        
        if (focusAnim.current > 0.02f) {
            D2D1_RECT_F ringRect = D2D1::RectF(rect.left - 1.5f, rect.top - 1.5f, rect.right + 1.5f, rect.bottom + 1.5f);
            ctx.DrawRoundedRect(ringRect, 7.5f, VortexTheme::AccentPurpleHex, 1.0f, 0.30f * focusAnim.current);
        }

        ctx.DrawRoundedRect(rect, 6.0f, bColor, 1.0f, bAlpha);

        // Leading Vector SVG Icon (No Emojis!)
        float iconLeft = rect.left + 12.0f;
        float textLeft = rect.left + 12.0f;
        if (leadingIcon != IconType::None) {
            float iconSize = 14.0f;
            float iconTop = rect.top + (rect.bottom - rect.top - iconSize) * 0.5f;
            D2D1_RECT_F iconRect = D2D1::RectF(iconLeft, iconTop, iconLeft + iconSize, iconTop + iconSize);
            
            if (ctx.pBrush) {
                UINT32 icColor = VortexTheme::LerpColor(VortexTheme::TextMutedHex, VortexTheme::AccentPurpleHex, focusAnim.current);
                ctx.pBrush->SetColor(VortexTheme::Color(icColor));
                IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, leadingIcon, iconRect, 1.5f);
            }
            textLeft = iconLeft + iconSize + 10.0f;
        }

        // Text or Placeholder
        D2D1_RECT_F textRect = D2D1::RectF(textLeft, rect.top, rect.right - 10.0f, rect.bottom);
        if (text.empty()) {
            ctx.DrawTextSimple(placeholder, textRect, ctx.pTextBody, VortexTheme::TextMutedHex, DWRITE_TEXT_ALIGNMENT_LEADING);
        } else {
            std::wstring display = isPassword ? std::wstring(text.length(), L'\u2022') : text;
            ctx.DrawTextSimple(display, textRect, ctx.pTextBody, VortexTheme::TextPrimaryHex, DWRITE_TEXT_ALIGNMENT_LEADING);
        }

        // Caret
        if (isFocused && showCaret) {
            std::wstring display = isPassword ? std::wstring(text.length(), L'\u2022') : text;
            IDWriteTextLayout* layout = nullptr;
            if (SUCCEEDED(ctx.pDWriteFactory->CreateTextLayout(display.c_str(), static_cast<UINT32>(display.length()), ctx.pTextBody, 1000.0f, 50.0f, &layout))) {
                DWRITE_TEXT_METRICS tm;
                layout->GetMetrics(&tm);
                float caretX = textLeft + tm.widthIncludingTrailingWhitespace + 1.0f;
                float caretY1 = rect.top + 10.0f;
                float caretY2 = rect.bottom - 10.0f;
                if (ctx.pBrush) {
                    ctx.pBrush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f));
                    ctx.pRenderTarget->DrawLine(D2D1::Point2F(caretX, caretY1), D2D1::Point2F(caretX, caretY2), ctx.pBrush, 1.5f);
                }
                layout->Release();
            }
        }
    }
};

// -------------------------------------------------------------
// UI CHECKBOX (SPRING VECTOR CHECKMARK ANIMATION)
// -------------------------------------------------------------
class UiCheckbox {
public:
    std::wstring label;
    D2D1_RECT_F rect = { 0, 0, 0, 0 };
    bool isChecked = false;
    AnimFloat checkAnim = AnimFloat(0.0f, 22.0f);
    std::function<void(bool)> onChanged;

    UiCheckbox(const std::wstring& lbl = L"", bool checked = false)
        : label(lbl), isChecked(checked) {
        checkAnim.Set(checked ? 1.0f : 0.0f);
    }

    bool Update(float dt) {
        checkAnim.target = isChecked ? 1.0f : 0.0f;
        return checkAnim.Update(dt);
    }

    void OnMouseDown(float x, float y) {
        if (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom) {
            isChecked = !isChecked;
            if (onChanged) onChanged(isChecked);
        }
    }

    void Draw(D2DContext& ctx) {
        float boxSize = 16.0f;
        float boxTop = rect.top + (rect.bottom - rect.top - boxSize) * 0.5f;
        D2D1_RECT_F boxRect = D2D1::RectF(rect.left, boxTop, rect.left + boxSize, boxTop + boxSize);

        UINT32 boxBg = VortexTheme::LerpColor(VortexTheme::InputBgHex, VortexTheme::AccentPurpleDarkHex, checkAnim.current);
        UINT32 boxBorder = VortexTheme::LerpColor(0x363640, VortexTheme::AccentPurpleHex, checkAnim.current);

        ctx.FillRoundedRect(boxRect, 3.5f, boxBg);
        ctx.DrawRoundedRect(boxRect, 3.5f, boxBorder, 1.0f);

        // Vector SVG Checkmark
        if (checkAnim.current > 0.05f && ctx.pBrush) {
            ctx.pBrush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, checkAnim.current));
            IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, IconType::Checkmark, boxRect, 1.6f);
        }

        // Label
        D2D1_RECT_F labelRect = D2D1::RectF(rect.left + boxSize + 8.0f, rect.top, rect.right, rect.bottom);
        UINT32 labelColor = VortexTheme::LerpColor(VortexTheme::TextSecondaryHex, 0xFFFFFF, checkAnim.current);
        ctx.DrawTextSimple(label, labelRect, ctx.pTextBody, labelColor, DWRITE_TEXT_ALIGNMENT_LEADING);
    }
};

// -------------------------------------------------------------
// UI TOGGLE SWITCH (FLUID PHYSICS TRACK & KNOB)
// -------------------------------------------------------------
class UiToggleSwitch {
public:
    std::wstring title;
    std::wstring description;
    D2D1_RECT_F rect = { 0, 0, 0, 0 };
    bool isOn = false;
    AnimFloat knobAnim = AnimFloat(0.0f, 20.0f);
    std::function<void(bool)> onToggle;

    UiToggleSwitch(const std::wstring& t = L"", const std::wstring& desc = L"", bool val = false)
        : title(t), description(desc), isOn(val) {
        knobAnim.Set(val ? 1.0f : 0.0f);
    }

    bool Update(float dt) {
        knobAnim.target = isOn ? 1.0f : 0.0f;
        return knobAnim.Update(dt);
    }

    void OnMouseDown(float x, float y) {
        if (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom) {
            isOn = !isOn;
            if (onToggle) onToggle(isOn);
        }
    }

    void Draw(D2DContext& ctx) {
        float swW = 38.0f;
        float swH = 20.0f;
        float swRight = rect.right - 12.0f;
        float swLeft = swRight - swW;
        float swTop = rect.top + (rect.bottom - rect.top - swH) * 0.5f;
        D2D1_RECT_F swRect = D2D1::RectF(swLeft, swTop, swRight, swTop + swH);

        // Smooth color interpolation for track
        UINT32 trackHex = VortexTheme::LerpColor(0x201D2C, VortexTheme::AccentPurpleDarkHex, knobAnim.current);
        UINT32 borderHex = VortexTheme::LerpColor(0x363045, VortexTheme::AccentPurpleHex, knobAnim.current);

        if (knobAnim.current > 0.05f) {
            D2D1_RECT_F glowRect = D2D1::RectF(swLeft - 1.5f, swTop - 1.5f, swRight + 1.5f, swTop + swH + 1.5f);
            ctx.DrawRoundedRect(glowRect, (swH + 3.0f) * 0.5f, VortexTheme::AccentPurpleHex, 1.0f, 0.25f * knobAnim.current);
        }

        ctx.FillRoundedRect(swRect, swH * 0.5f, trackHex);
        ctx.DrawRoundedRect(swRect, swH * 0.5f, borderHex, 1.0f);

        // Circular knob with soft depth
        float knobR = (swH - 4.0f) * 0.5f;
        float knobX = (swLeft + 2.0f + knobR) + (swW - 4.0f - knobR * 2.0f) * knobAnim.current;
        float knobY = swTop + swH * 0.5f;

        if (ctx.pBrush) {
            ctx.pBrush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f));
            ctx.pRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knobX, knobY), knobR, knobR), ctx.pBrush);
        }

        // Title and Description
        float textH = (description.empty()) ? (rect.bottom - rect.top) : (rect.bottom - rect.top) * 0.55f;
        D2D1_RECT_F titleRect = D2D1::RectF(rect.left + 12.0f, rect.top + 3.0f, swLeft - 10.0f, rect.top + textH);
        ctx.DrawTextSimple(title, titleRect, ctx.pTextBody, VortexTheme::TextPrimaryHex, DWRITE_TEXT_ALIGNMENT_LEADING);

        if (!description.empty()) {
            D2D1_RECT_F descRect = D2D1::RectF(rect.left + 12.0f, rect.top + textH, swLeft - 10.0f, rect.bottom - 3.0f);
            ctx.DrawTextSimple(description, descRect, ctx.pTextSmall, VortexTheme::TextMutedHex, DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    }
};

// -------------------------------------------------------------
// UI SLIDER (SMOOTH DRAG & GLOWING ACCENT TRACK)
// -------------------------------------------------------------
class UiSlider {
public:
    std::wstring title;
    float value = 0.5f;
    float minVal = 0.0f;
    float maxVal = 100.0f;
    std::wstring unit = L"%";
    D2D1_RECT_F rect = { 0, 0, 0, 0 };
    bool isDragging = false;
    bool isHovered = false;
    AnimFloat hoverAnim = AnimFloat(0.0f, 18.0f);
    std::function<void(float)> onChanged;

    UiSlider(const std::wstring& t = L"", float val = 50.0f, float minV = 0.0f, float maxV = 100.0f, const std::wstring& u = L"%")
        : title(t), minVal(minV), maxVal(maxV), unit(u) {
        value = (val - minV) / (maxV - minV);
    }

    bool Update(float dt) {
        hoverAnim.target = (isDragging || isHovered) ? 1.0f : 0.0f;
        return hoverAnim.Update(dt);
    }

    float GetActualValue() const {
        return minVal + value * (maxVal - minVal);
    }

    bool HitTest(float x, float y) const {
        return x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom;
    }

    void OnMouseMove(float x, float y) {
        isHovered = HitTest(x, y);
        if (isDragging) {
            UpdateValueFromMouse(x);
        }
    }

    void OnMouseDown(float x, float y) {
        if (HitTest(x, y)) {
            isDragging = true;
            UpdateValueFromMouse(x);
        }
    }

    void OnMouseUp(float x, float y) {
        isDragging = false;
    }

    void UpdateValueFromMouse(float x) {
        float trackLeft = rect.left + 12.0f;
        float trackRight = rect.right - 12.0f;
        float newVal = (x - trackLeft) / (trackRight - trackLeft);
        if (newVal < 0.0f) newVal = 0.0f;
        if (newVal > 1.0f) newVal = 1.0f;
        if (std::abs(newVal - value) > 0.001f) {
            value = newVal;
            if (onChanged) onChanged(GetActualValue());
        }
    }

    void Draw(D2DContext& ctx) {
        // Title
        D2D1_RECT_F titleRect = D2D1::RectF(rect.left + 12.0f, rect.top + 2.0f, rect.right - 80.0f, rect.top + 20.0f);
        ctx.DrawTextSimple(title, titleRect, ctx.pTextBody, VortexTheme::TextPrimaryHex, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Value text
        WCHAR valBuf[32];
        if (maxVal <= 2.5f && minVal >= -0.5f) {
            if (maxVal - minVal <= 0.3f) {
                swprintf_s(valBuf, L"%.3f", GetActualValue());
            } else {
                swprintf_s(valBuf, L"%.2f", GetActualValue());
            }
        } else {
            swprintf_s(valBuf, L"%.0f %s", GetActualValue(), unit.c_str());
        }
        D2D1_RECT_F valRect = D2D1::RectF(rect.right - 100.0f, rect.top + 2.0f, rect.right - 12.0f, rect.top + 20.0f);
        UINT32 valColor = VortexTheme::LerpColor(VortexTheme::AccentPurpleHex, 0xC4B5FD, hoverAnim.current);
        ctx.DrawTextSimple(valBuf, valRect, ctx.pTextSmall, valColor, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // Track line
        float trackLeft = rect.left + 12.0f;
        float trackRight = rect.right - 12.0f;
        float trackY = rect.bottom - 10.0f;
        float trackW = trackRight - trackLeft;

        D2D1_RECT_F bgTrack = D2D1::RectF(trackLeft, trackY - 2.0f, trackRight, trackY + 2.0f);
        ctx.FillRoundedRect(bgTrack, 2.0f, 0x222228);

        float fillX = trackLeft + trackW * value;
        D2D1_RECT_F fillTrack = D2D1::RectF(trackLeft, trackY - 2.0f, fillX, trackY + 2.0f);
        ctx.FillRoundedRect(fillTrack, 2.0f, VortexTheme::AccentPurpleHex);

        // Knob with hover scale
        float knobR = 6.0f + 1.5f * hoverAnim.current;
        if (ctx.pBrush) {
            if (hoverAnim.current > 0.05f) {
                ctx.pBrush->SetColor(VortexTheme::Color(VortexTheme::AccentPurpleHex, 0.30f * hoverAnim.current));
                ctx.pRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillX, trackY), knobR + 3.0f, knobR + 3.0f), ctx.pBrush);
            }
            ctx.pBrush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f));
            ctx.pRenderTarget->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillX, trackY), knobR, knobR), ctx.pBrush);
            ctx.pBrush->SetColor(VortexTheme::Color(VortexTheme::AccentPurpleDarkHex));
            ctx.pRenderTarget->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(fillX, trackY), knobR, knobR), ctx.pBrush, 1.5f);
        }
    }
};

// -------------------------------------------------------------
// UI TITLE BAR (MODERN WINDOWS 11 STYLE)
// -------------------------------------------------------------
class UiTitleBar {
public:
    std::wstring title = L"V-OPTIMIZER PRO";
    std::wstring badge = L"v1.0";
    D2D1_RECT_F rect = { 0, 0, 0, 0 };

    bool minHovered = false;
    bool closeHovered = false;
    AnimFloat closeHoverAnim = AnimFloat(0.0f, 20.0f);
    AnimFloat minHoverAnim = AnimFloat(0.0f, 20.0f);
    std::function<void()> onClose;
    std::function<void()> onMinimize;

    D2D1_RECT_F GetMinBtnRect() const {
        float w = 46.0f;
        float r = rect.right - w;
        return D2D1::RectF(r - w, rect.top, r, rect.bottom);
    }

    D2D1_RECT_F GetCloseBtnRect() const {
        float w = 46.0f;
        return D2D1::RectF(rect.right - w, rect.top, rect.right, rect.bottom);
    }

    bool HitTestMin(float x, float y) const {
        D2D1_RECT_F r = GetMinBtnRect();
        return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
    }

    bool HitTestClose(float x, float y) const {
        D2D1_RECT_F r = GetCloseBtnRect();
        return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
    }

    bool Update(float dt) {
        closeHoverAnim.target = closeHovered ? 1.0f : 0.0f;
        minHoverAnim.target = minHovered ? 1.0f : 0.0f;
        return closeHoverAnim.Update(dt) || minHoverAnim.Update(dt);
    }

    void OnMouseMove(float x, float y) {
        minHovered = HitTestMin(x, y);
        closeHovered = HitTestClose(x, y);
    }

    bool OnMouseDown(HWND hWnd, float x, float y) {
        if (HitTestClose(x, y)) {
            if (onClose) onClose();
            return true;
        }
        if (HitTestMin(x, y)) {
            if (onMinimize) onMinimize();
            return true;
        }
        if (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom) {
            ReleaseCapture();
            SendMessage(hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return true;
        }
        return false;
    }

    void Draw(D2DContext& ctx) {
        float h = rect.bottom - rect.top;

        // Subtly frosted bar background
        ctx.FillRoundedRect(rect, 0.0f, 0x0E0D14, 0.50f);

        // Authentic User Logo
        float iconSize = 18.0f;
        float iconTop = rect.top + (h - iconSize) * 0.5f;
        D2D1_RECT_F iconRect = D2D1::RectF(rect.left + 12.0f, iconTop, rect.left + 12.0f + iconSize, iconTop + iconSize);

        if (ctx.pLogoBitmap) {
            ctx.pRenderTarget->DrawBitmap(ctx.pLogoBitmap, iconRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else if (ctx.pBrush) {
            ctx.pBrush->SetColor(VortexTheme::Color(VortexTheme::AccentPurpleHex));
            IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, IconType::Lightning, iconRect, 1.4f);
        }

        // Title text
        D2D1_RECT_F titleRect = D2D1::RectF(rect.left + 36.0f, rect.top, rect.left + 220.0f, rect.bottom);
        ctx.DrawTextSimple(title, titleRect, ctx.pTextHeader, VortexTheme::TextPrimaryHex, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Version badge pill
        if (!badge.empty()) {
            float badgeW = 38.0f;
            float badgeH = 17.0f;
            float badgeX = rect.left + 155.0f;
            float badgeY = rect.top + (h - badgeH) * 0.5f;
            D2D1_RECT_F badgePill = D2D1::RectF(badgeX, badgeY, badgeX + badgeW, badgeY + badgeH);
            ctx.FillRoundedRect(badgePill, 3.5f, VortexTheme::AccentPurpleDarkHex, 0.45f);
            ctx.DrawRoundedRect(badgePill, 3.5f, VortexTheme::AccentPurpleHex, 1.0f, 0.70f);
            ctx.DrawTextSimple(badge, badgePill, ctx.pTextSmall, 0xD8B4FE, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        // Minimize & Close Buttons
        float btnW = 46.0f;
        D2D1_RECT_F minRect = D2D1::RectF(rect.right - btnW * 2.0f, rect.top, rect.right - btnW, rect.bottom);
        D2D1_RECT_F closeRect = D2D1::RectF(rect.right - btnW, rect.top, rect.right, rect.bottom);

        if (minHoverAnim.current > 0.01f) {
            ctx.FillRoundedRect(minRect, 0.0f, 0x242032, minHoverAnim.current * 0.65f);
        }
        if (closeHoverAnim.current > 0.01f) {
            ctx.FillRoundedRect(closeRect, 0.0f, VortexTheme::CloseRedHoverHex, closeHoverAnim.current);
        }

        if (ctx.pBrush) {
            ctx.pBrush->SetColor(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.85f));
            float minIconSize = 10.0f;
            D2D1_RECT_F minIconRect = D2D1::RectF(
                minRect.left + (btnW - minIconSize) * 0.5f,
                minRect.top + (h - minIconSize) * 0.5f,
                minRect.left + (btnW + minIconSize) * 0.5f,
                minRect.top + (h + minIconSize) * 0.5f
            );
            IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, IconType::Minimize, minIconRect, 1.5f);

            float closeIconSize = 10.0f;
            D2D1_RECT_F closeIconRect = D2D1::RectF(
                closeRect.left + (btnW - closeIconSize) * 0.5f,
                closeRect.top + (h - closeIconSize) * 0.5f,
                closeRect.left + (btnW + closeIconSize) * 0.5f,
                closeRect.top + (h + closeIconSize) * 0.5f
            );
            IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, IconType::Close, closeIconRect, 1.5f);
        }
    }
};

// -------------------------------------------------------------
// UI LOG CONSOLE PANEL (DIAGNOSTICS / ACTIVITY LOG)
// -------------------------------------------------------------
struct LogMessage {
    std::wstring timestamp;
    std::wstring source;
    std::wstring message;
};

class UiLogPanel {
public:
    D2D1_RECT_F rect = { 0, 0, 0, 0 };

    void Draw(D2DContext& ctx, const std::vector<LogMessage>& logs) {
        ctx.FillRoundedRect(rect, 0.0f, VortexTheme::LogPanelHex);
        D2D1_RECT_F leftBorder = D2D1::RectF(rect.left, rect.top, rect.left + 1.0f, rect.bottom);
        ctx.FillRoundedRect(leftBorder, 0.0f, VortexTheme::BorderHex);

        // Header
        D2D1_RECT_F headTitle = D2D1::RectF(rect.left + 16.0f, rect.top + 14.0f, rect.right - 40.0f, rect.top + 32.0f);
        ctx.DrawTextSimple(L"SYSTEM LOGS", headTitle, ctx.pTextHeader, VortexTheme::TextSecondaryHex, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Green live pulse dot
        float dotSize = 6.0f;
        float dotX = rect.right - 22.0f;
        float dotY = rect.top + 22.0f;
        D2D1_RECT_F dotRect = D2D1::RectF(dotX - dotSize * 0.5f, dotY - dotSize * 0.5f, dotX + dotSize * 0.5f, dotY + dotSize * 0.5f);
        ctx.FillRoundedRect(dotRect, dotSize * 0.5f, VortexTheme::StatusGreenHex);

        D2D1_RECT_F headSep = D2D1::RectF(rect.left, rect.top + 42.0f, rect.right, rect.top + 43.0f);
        ctx.FillRoundedRect(headSep, 0.0f, VortexTheme::BorderHex);

        // Log Entries
        float lineH = 19.0f;
        float startY = rect.top + 50.0f;
        int maxLines = static_cast<int>((rect.bottom - startY - 10.0f) / lineH);
        int total = static_cast<int>(logs.size());
        int startIdx = (total > maxLines) ? (total - maxLines) : 0;

        for (int i = startIdx; i < total; ++i) {
            float curY = startY + (i - startIdx) * lineH;
            D2D1_RECT_F lineRect = D2D1::RectF(rect.left + 14.0f, curY, rect.right - 14.0f, curY + lineH);

            UINT32 srcColor = VortexTheme::AccentPurpleHex;
            if (logs[i].source == L"Engine") srcColor = 0x60A5FA;
            else if (logs[i].source == L"Auth") srcColor = 0xF59E0B;
            else if (logs[i].source == L"System") srcColor = 0x34D399;
            else if (logs[i].source == L"Visuals") srcColor = 0xC084FC;

            std::wstring fullLine = L"[" + logs[i].timestamp + L"] [" + logs[i].source + L"] " + logs[i].message;
            ctx.DrawTextSimple(fullLine, lineRect, ctx.pTextMono, srcColor, DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    }
};

// -------------------------------------------------------------
// UI FLOATING TOAST NOTIFICATION (GLIDE & FADE TRANSITION)
// -------------------------------------------------------------
class UiToast {
public:
    std::wstring message;
    bool isError = false;
    float displayTimer = 0.0f;
    AnimFloat animAlpha = AnimFloat(0.0f, 16.0f);
    AnimFloat animSlideY = AnimFloat(12.0f, 16.0f);

    void Show(const std::wstring& msg, bool err = false) {
        message = msg;
        isError = err;
        displayTimer = 2.6f;
        animAlpha.target = 1.0f;
        animSlideY.Set(12.0f);
        animSlideY.AnimateTo(0.0f);
    }

    bool Update(float dt) {
        if (displayTimer > 0.0f) {
            displayTimer -= dt;
            if (displayTimer <= 0.0f) {
                animAlpha.target = 0.0f;
                animSlideY.AnimateTo(12.0f);
            }
        }
        bool a1 = animAlpha.Update(dt);
        bool a2 = animSlideY.Update(dt);
        return a1 || a2 || displayTimer > 0.0f;
    }

    void Draw(D2DContext& ctx, float centerX, float bottomY) {
        if (animAlpha.current < 0.02f) return;

        float toastW = 320.0f;
        float toastH = 36.0f;
        float left = centerX - toastW * 0.5f;
        float bottom = bottomY - animSlideY.current;
        D2D1_RECT_F toastRect = D2D1::RectF(left, bottom - toastH, left + toastW, bottom);

        // Soft outer ambient drop-shadow
        D2D1_RECT_F shadowRect = D2D1::RectF(left - 2.0f, bottom - toastH - 2.0f, left + toastW + 2.0f, bottom + 2.0f);
        ctx.DrawRoundedRect(shadowRect, 8.0f, isError ? 0xEF4444 : 0x8B5CF6, 1.5f, 0.25f * animAlpha.current);

        ctx.FillRoundedRect(toastRect, 6.0f, 0x141022, animAlpha.current * 0.95f);
        ctx.DrawRoundedRect(toastRect, 6.0f, isError ? 0xEF4444 : 0x7C3AED, 1.0f, animAlpha.current);

        ctx.DrawTextSimple(message, toastRect, ctx.pTextBody, isError ? 0xFF8888 : 0xF5F3FF, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, animAlpha.current);
    }
};
