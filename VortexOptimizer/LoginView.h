#pragma once
#include <windows.h>
#include <string>
#include <memory>
#include <cmath>
#include <fstream>
#include <thread>
#include <shlobj.h>
#include "D2DContext.h"
#include "UIComponents.h"
#include "skCrypter.h"
#include "LicenseAuth.h"

class LoginView {
public:
    KeyAuth::api authApp;

    UiTabSelector tabAuth;
    UiTextBox txtUser    = UiTextBox(L"Username", false, IconType::User);
    UiTextBox txtPass    = UiTextBox(L"Password", true, IconType::Lock);
    UiTextBox txtLicense = UiTextBox(L"License Key", false, IconType::Key);
    UiCheckbox chkSaveLogin = UiCheckbox(L"Remember Credentials", true);
    UiButton btnSubmit   = UiButton(L"LOGIN", ButtonStyle::PrimaryPurple);

    UiToast toast;
    std::function<void(const std::wstring& user)> onLoginSuccess;

    float logoTimer = 0.0f;
    bool isAuthenticating = false;
    float lastW = 340.0f;
    float lastH = 540.0f;

    AnimFloat formAlpha = AnimFloat(1.0f, 16.0f);
    AnimFloat formSlideY = AnimFloat(0.0f, 16.0f);

    static std::string WideToUtf8(const std::wstring& wstr) {
        if (wstr.empty()) return "";
        int size = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
        std::string str(size, 0);
        WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), &str[0], size, nullptr, nullptr);
        return str;
    }

    static std::wstring Utf8ToWide(const std::string& str) {
        if (str.empty()) return L"";
        int size = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
        std::wstring wstr(size, 0);
        MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), &wstr[0], size);
        return wstr;
    }

    static std::wstring GetConfigDir() {
        WCHAR path[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) {
            std::wstring dir = std::wstring(path) + L"\\V-Optimizer Pro";
            CreateDirectoryW(dir.c_str(), nullptr);
            return dir;
        }
        return L"";
    }

    void SaveStoredCredentials(const std::wstring& user, const std::wstring& pass) {
        std::wstring dir = GetConfigDir();
        if (dir.empty()) return;
        std::wofstream out(dir + L"\\auth.dat");
        if (out.is_open()) {
            out << user << L"\n";
            out << pass << L"\n";
            out.close();
        }
    }

    void LoadStoredCredentials() {
        std::wstring dir = GetConfigDir();
        if (dir.empty()) return;
        std::wifstream in(dir + L"\\auth.dat");
        if (in.is_open()) {
            std::wstring user, pass;
            if (std::getline(in, user)) txtUser.text = user;
            if (std::getline(in, pass)) txtPass.text = pass;
            in.close();
        }
    }

    void UpdateControlsLayout() {
        float inputW = lastW - 48.0f;
        float inputH = 40.0f;

        if (tabAuth.selectedIndex == 0) {
            // TAB 0: LOGIN
            txtUser.rect = D2D1::RectF(24.0f, 220.0f, 24.0f + inputW, 220.0f + inputH);
            txtPass.rect = D2D1::RectF(24.0f, 272.0f, 24.0f + inputW, 272.0f + inputH);
            chkSaveLogin.rect = D2D1::RectF(24.0f, 324.0f, 24.0f + inputW, 346.0f);
            btnSubmit.rect = D2D1::RectF(24.0f, 360.0f, 24.0f + inputW, 360.0f + 42.0f);
            btnSubmit.text = L"LOGIN";
        } else {
            // TAB 1: REGISTER
            txtUser.rect = D2D1::RectF(24.0f, 214.0f, 24.0f + inputW, 214.0f + 38.0f);
            txtPass.rect = D2D1::RectF(24.0f, 258.0f, 24.0f + inputW, 258.0f + 38.0f);
            txtLicense.rect = D2D1::RectF(24.0f, 302.0f, 24.0f + inputW, 302.0f + 38.0f);
            btnSubmit.rect = D2D1::RectF(24.0f, 356.0f, 24.0f + inputW, 356.0f + 42.0f);
            btnSubmit.text = L"REGISTER";
        }
    }

    LoginView() : authApp(
        skCrypt("voptimizerpro").decrypt(),
        skCrypt("ExW4O0Ru2T").decrypt(),
        skCrypt("1ea8476eb64ddbd2c1de0cb550253ed290404540d115b69af1561fe0146a40c5").decrypt(),
        skCrypt("1.0").decrypt(),
        skCrypt("https://licenseauth.help/api/1.3/").decrypt(),
        skCrypt("").decrypt()
    ) {
        tabAuth.SetTabs({ L"Login", L"Register" });
        tabAuth.onTabChanged = [this](int idx) {
            UpdateControlsLayout();
            formAlpha.Set(0.20f);
            formAlpha.AnimateTo(1.0f);
            formSlideY.Set(8.0f);
            formSlideY.AnimateTo(0.0f);
        };

        LoadStoredCredentials();

        // Background initialization of LicenseAuth
        std::thread([this]() {
            authApp.init();
        }).detach();

        btnSubmit.onClick = [this]() {
            if (isAuthenticating) return;

            if (tabAuth.selectedIndex == 0) {
                // 1. Username / Password Login
                if (txtUser.text.empty() || txtPass.text.empty()) {
                    toast.Show(L"Username and password required!", true);
                    return;
                }
                toast.Show(L"Authenticating account...", false);
                isAuthenticating = true;

                std::wstring wU = txtUser.text;
                std::wstring wP = txtPass.text;
                std::thread([this, wU, wP]() {
                    std::string u = WideToUtf8(wU);
                    std::string p = WideToUtf8(wP);
                    bool ok = authApp.login(u, p);
                    isAuthenticating = false;

                    if (ok) {
                        if (chkSaveLogin.isChecked) {
                            SaveStoredCredentials(wU, wP);
                        }
                        toast.Show(L"Succes", false);
                        if (onLoginSuccess) onLoginSuccess(wU);
                    } else {
                        std::wstring msg = authApp.response.message.empty() ? L"Login failed." : Utf8ToWide(authApp.response.message);
                        toast.Show(msg, true);
                    }
                }).detach();

            } else {
                // 2. Registration with License Key
                if (txtUser.text.empty() || txtPass.text.empty() || txtLicense.text.empty()) {
                    toast.Show(L"All fields are required!", true);
                    return;
                }
                toast.Show(L"Registering account...", false);
                isAuthenticating = true;

                std::wstring wU = txtUser.text;
                std::wstring wP = txtPass.text;
                std::wstring wK = txtLicense.text;
                std::thread([this, wU, wP, wK]() {
                    std::string u = WideToUtf8(wU);
                    std::string p = WideToUtf8(wP);
                    std::string k = WideToUtf8(wK);
                    bool ok = authApp.regstr(u, p, k);
                    isAuthenticating = false;

                    if (ok) {
                        toast.Show(L"Registration successful! Please login.", false);
                        tabAuth.SetSelected(0);
                        UpdateControlsLayout();
                    } else {
                        std::wstring msg = authApp.response.message.empty() ? L"Registration failed." : Utf8ToWide(authApp.response.message);
                        toast.Show(msg, true);
                    }
                }).detach();
            }
        };
    }

    void Layout(float width, float height) {
        lastW = width;
        lastH = height;

        // Sliding Tabs
        tabAuth.rect = D2D1::RectF(24.0f, 168.0f, width - 24.0f, 204.0f);
        tabAuth.UpdateTargetLayout();

        UpdateControlsLayout();
    }

    bool Update(float dt) {
        logoTimer += dt;

        bool anim = true; // Continuous floating logo & glowing aura animation
        anim |= tabAuth.Update(dt);
        anim |= formAlpha.Update(dt);
        anim |= formSlideY.Update(dt);
        anim |= txtUser.Update(dt);
        anim |= txtPass.Update(dt);
        anim |= txtLicense.Update(dt);
        anim |= chkSaveLogin.Update(dt);
        anim |= btnSubmit.Update(dt);
        anim |= toast.Update(dt);
        return anim;
    }

    void OnMouseMove(float x, float y) {
        tabAuth.OnMouseMove(x, y);
        btnSubmit.OnMouseMove(x, y);
    }

    void OnMouseDown(float x, float y) {
        int prevIdx = tabAuth.selectedIndex;
        tabAuth.OnMouseDown(x, y);
        if (tabAuth.selectedIndex != prevIdx) {
            UpdateControlsLayout();
            formAlpha.Set(0.20f);
            formAlpha.AnimateTo(1.0f);
            formSlideY.Set(8.0f);
            formSlideY.AnimateTo(0.0f);
        }

        if (tabAuth.selectedIndex == 0) {
            txtUser.OnMouseDown(x, y);
            txtPass.OnMouseDown(x, y);
            chkSaveLogin.OnMouseDown(x, y);
        } else {
            txtUser.OnMouseDown(x, y);
            txtPass.OnMouseDown(x, y);
            txtLicense.OnMouseDown(x, y);
        }
        btnSubmit.OnMouseDown(x, y);
    }

    void OnMouseUp(float x, float y) {
        btnSubmit.OnMouseUp(x, y);
    }

    void OnChar(WCHAR ch) {
        if (tabAuth.selectedIndex == 0) {
            if (txtUser.isFocused) txtUser.OnChar(ch);
            else if (txtPass.isFocused) txtPass.OnChar(ch);
        } else {
            if (txtUser.isFocused) txtUser.OnChar(ch);
            else if (txtPass.isFocused) txtPass.OnChar(ch);
            else if (txtLicense.isFocused) txtLicense.OnChar(ch);
        }
    }

    void Draw(D2DContext& ctx, float width, float height) {
        // Floating translucent frosted glass card
        D2D1_RECT_F cardRect = D2D1::RectF(10.0f, 36.0f, width - 10.0f, height - 10.0f);
        ctx.FillRoundedRect(cardRect, 14.0f, 0x12101A, 0.32f);
        ctx.DrawRoundedRect(cardRect, 14.0f, 0x483568, 1.0f, 0.50f);

        // Dynamic floating animation for logo avatar
        float logoBob = sinf(logoTimer * 2.2f) * 3.5f;
        float haloPulse = 0.5f + 0.5f * sinf(logoTimer * 3.0f);

        float logoSize = 78.0f;
        float logoX = width * 0.5f;
        float logoY = 96.0f + logoBob;
        D2D1_RECT_F avatarRect = D2D1::RectF(logoX - logoSize * 0.5f, logoY - logoSize * 0.5f, logoX + logoSize * 0.5f, logoY + logoSize * 0.5f);

        // Breathing glowing halo aura around the logo
        float haloR = (logoSize + 12.0f) * 0.5f;
        D2D1_RECT_F haloRect = D2D1::RectF(logoX - haloR, logoY - haloR, logoX + haloR, logoY + haloR);
        ctx.DrawRoundedRect(haloRect, haloR, VortexTheme::AccentPurpleHex, 1.5f, 0.20f + 0.35f * haloPulse);

        // Clean circular base
        ctx.FillRoundedRect(avatarRect, logoSize * 0.5f, 0x181722, 0.90f);
        ctx.DrawRoundedRect(avatarRect, logoSize * 0.5f, 0x342F46, 1.0f);

        // Render authentic user logo with crisp filtering
        if (ctx.pLogoBitmap) {
            ctx.pRenderTarget->DrawBitmap(ctx.pLogoBitmap, avatarRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else if (ctx.pBrush) {
            D2D1_RECT_F boltRect = D2D1::RectF(logoX - 18.0f, logoY - 22.0f, logoX + 18.0f, logoY + 22.0f);
            ctx.pBrush->SetColor(VortexTheme::Color(VortexTheme::AccentPurpleHex));
            IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, IconType::Lightning, boltRect, 1.8f);
        }

        tabAuth.Draw(ctx);

        // Form controls with smooth glide & fade transition
        D2D1::Matrix3x2F originalTransform;
        ctx.pRenderTarget->GetTransform(&originalTransform);
        if (std::abs(formSlideY.current) > 0.01f) {
            ctx.pRenderTarget->SetTransform(originalTransform * D2D1::Matrix3x2F::Translation(0.0f, formSlideY.current));
        }

        if (tabAuth.selectedIndex == 0) {
            txtUser.Draw(ctx);
            txtPass.Draw(ctx);
            chkSaveLogin.Draw(ctx);
        } else {
            txtUser.Draw(ctx);
            txtPass.Draw(ctx);
            txtLicense.Draw(ctx);
        }

        btnSubmit.Draw(ctx);

        ctx.pRenderTarget->SetTransform(originalTransform);

        toast.Draw(ctx, width * 0.5f, height - 16.0f);
    }
};
