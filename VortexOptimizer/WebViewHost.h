#pragma once
#include <windows.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <wrl/event.h>
#include <string>
#include <vector>
#include <functional>
#include "WebView2.h"
#include "VpakLoader.h"

#pragma comment(lib, "shlwapi.lib")

#ifndef IDR_WV2
#define IDR_WV2 902
#endif

using namespace Microsoft::WRL;

typedef HRESULT (STDAPICALLTYPE *PFN_CreateCoreWebView2EnvironmentWithOptions)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions* environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* environmentCreatedHandler);

class WebViewHost {
public:
    HWND m_hWnd = nullptr;
    ComPtr<ICoreWebView2Environment> m_env;
    ComPtr<ICoreWebView2Controller> m_controller;
    ComPtr<ICoreWebView2> m_webview;
    HMODULE m_hLoader = nullptr;
    std::function<void(const std::wstring&)> m_onMessage;
    std::function<void()> m_onReady;
    bool m_isReady = false;
    bool m_usingVpak = false;

    WebViewHost() {}

    ~WebViewHost() {
        if (m_controller) {
            m_controller->Close();
        }
        if (m_hLoader) {
            FreeLibrary(m_hLoader);
            m_hLoader = nullptr;
        }
    }

    static std::wstring PathToFileUri(const std::wstring& path) {
        WCHAR full[MAX_PATH] = { 0 };
        GetFullPathNameW(path.c_str(), MAX_PATH, full, nullptr);
        std::wstring uri = L"file:///";
        for (size_t i = 0; full[i]; i++) {
            if (full[i] == L'\\') uri += L'/';
            else if (full[i] == L' ') uri += L"%20";
            else uri += full[i];
        }
        return uri;
    }

    static HMODULE LoadEmbeddedWebView2Loader(const std::wstring& cacheDir) {
        HMODULE hMod = GetModuleHandleW(nullptr);
        HRSRC hRes = FindResourceW(hMod, MAKEINTRESOURCEW(IDR_WV2), RT_RCDATA);
        if (!hRes) return nullptr;

        DWORD sz = SizeofResource(hMod, hRes);
        HGLOBAL hMem = LoadResource(hMod, hRes);
        const void* pData = hMem ? LockResource(hMem) : nullptr;
        if (!pData || sz == 0) return nullptr;

        std::wstring dllPath = cacheDir + L"\\WebView2Loader.dll";
        HANDLE hFile = CreateFileW(dllPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(hFile, pData, sz, &written, nullptr);
            CloseHandle(hFile);
        }
        return LoadLibraryW(dllPath.c_str());
    }

    void SetupController(ICoreWebView2Environment* env, const std::wstring& initialUrl) {
        if (!env || !m_hWnd) return;
        m_env = env;

        env->CreateCoreWebView2Controller(m_hWnd,
            Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                [this, initialUrl](HRESULT res, ICoreWebView2Controller* controller) -> HRESULT {
                    if (FAILED(res) || !controller) return res;

                    m_controller = controller;
                    m_controller->get_CoreWebView2(&m_webview);

                    if (!m_webview) return E_FAIL;

                    ComPtr<ICoreWebView2Settings> settings;
                    m_webview->get_Settings(&settings);
                    if (settings) {
                        settings->put_AreDefaultContextMenusEnabled(FALSE);
                        settings->put_IsStatusBarEnabled(FALSE);
                        settings->put_AreDevToolsEnabled(FALSE);
                        settings->put_AreDefaultScriptDialogsEnabled(FALSE);
                        settings->put_IsZoomControlEnabled(FALSE);
                        settings->put_IsBuiltInErrorPageEnabled(FALSE);
#ifdef __ICoreWebView2Settings4_INTERFACE_DEFINED__
                        ComPtr<ICoreWebView2Settings4> settings4;
                        if (SUCCEEDED(settings.As(&settings4)) && settings4) {
                            settings4->put_IsPasswordAutosaveEnabled(FALSE);
                            settings4->put_IsGeneralAutofillEnabled(FALSE);
                        }
#endif
                    }

                    // Total lockdown: block all browser accelerators (F1-F12, Ctrl+R, DevTools, inspect, print, etc.)
                    EventRegistrationToken accelToken;
                    m_controller->add_AcceleratorKeyPressed(
                        Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
                            [](ICoreWebView2Controller* sender, ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT {
                                COREWEBVIEW2_KEY_EVENT_KIND kind;
                                args->get_KeyEventKind(&kind);
                                if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN || kind == COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN) {
                                    UINT key = 0;
                                    args->get_VirtualKey(&key);

                                    bool isCtrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                                    bool isShift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                                    bool isAlt = (GetKeyState(VK_MENU) & 0x8000) != 0;

                                    if (key >= VK_F1 && key <= VK_F12) {
                                        args->put_Handled(TRUE);
                                        return S_OK;
                                    }

                                    if (isAlt && (key == VK_LEFT || key == VK_RIGHT)) {
                                        args->put_Handled(TRUE);
                                        return S_OK;
                                    }

                                    if (isCtrl) {
                                        if (key == 'R' || key == 'U' || key == 'P' || key == 'S' ||
                                            key == 'O' || key == 'N' || key == 'T' || key == 'W' ||
                                            key == 'J' || key == 'H' || key == 'E' || key == 'L' ||
                                            key == 'F' || key == 'G' ||
                                            key == VK_OEM_PLUS || key == VK_OEM_MINUS ||
                                            key == '0' || key == VK_NUMPAD0 || key == VK_ADD || key == VK_SUBTRACT) {
                                            args->put_Handled(TRUE);
                                            return S_OK;
                                        }

                                        if (isShift && (key == 'I' || key == 'J' || key == 'C')) {
                                            args->put_Handled(TRUE);
                                            return S_OK;
                                        }
                                    }
                                }
                                return S_OK;
                            }).Get(), &accelToken);

                    if (m_usingVpak && m_env) {
                        std::wstring filterUri = skCryptW("https://voptimizer.app/*");
                        std::wstring prefixUri = skCryptW("https://voptimizer.app/");
                        m_webview->AddWebResourceRequestedFilter(filterUri.c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                        EventRegistrationToken resToken;
                        m_webview->add_WebResourceRequested(
                            Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                                [this, prefixUri](ICoreWebView2* sender, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                    ComPtr<ICoreWebView2WebResourceRequest> req;
                                    if (FAILED(args->get_Request(&req)) || !req) return S_OK;

                                    LPWSTR uriRaw = nullptr;
                                    if (FAILED(req->get_Uri(&uriRaw)) || !uriRaw) return S_OK;
                                    std::wstring uri(uriRaw);
                                    CoTaskMemFree(uriRaw);

                                    if (uri.rfind(prefixUri, 0) != 0) return S_OK;

                                    std::wstring rel = uri.substr(prefixUri.size());
                                    const std::vector<BYTE>* asset = VpakLoader::FindAsset(rel);
                                    if (asset) {
                                        IStream* pStream = SHCreateMemStream(asset->data(), static_cast<UINT>(asset->size()));
                                        if (pStream) {
                                            std::wstring headers = L"Content-Type: " + VpakLoader::GetMimeType(rel) + L"\r\nCache-Control: no-store\r\n";
                                            ComPtr<ICoreWebView2WebResourceResponse> resp;
                                            if (SUCCEEDED(m_env->CreateWebResourceResponse(pStream, 200, L"OK", headers.c_str(), &resp)) && resp) {
                                                args->put_Response(resp.Get());
                                            }
                                            pStream->Release();
                                        }
                                    } else {
                                        ComPtr<ICoreWebView2WebResourceResponse> resp404;
                                        if (SUCCEEDED(m_env->CreateWebResourceResponse(nullptr, 404, L"Not Found", L"", &resp404)) && resp404) {
                                            args->put_Response(resp404.Get());
                                        }
                                    }
                                    return S_OK;
                                }).Get(), &resToken);
                    }

                    EventRegistrationToken token;
                    m_webview->add_WebMessageReceived(
                        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                            [this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                LPWSTR messageRaw = nullptr;
                                if (SUCCEEDED(args->TryGetWebMessageAsString(&messageRaw)) && messageRaw) {
                                    if (m_onMessage) {
                                        m_onMessage(messageRaw);
                                    }
                                    CoTaskMemFree(messageRaw);
                                }
                                return S_OK;
                            }).Get(), &token);

                    Resize();
                    m_controller->put_IsVisible(TRUE);

                    if (m_usingVpak) {
                        std::wstring entryUri = skCryptW("https://voptimizer.app/index.html");
                        m_webview->Navigate(entryUri.c_str());
                    } else if (!initialUrl.empty()) {
                        std::wstring targetUrl = PathToFileUri(initialUrl);
                        m_webview->Navigate(targetUrl.c_str());
                    }

                    WCHAR curUser[256] = { 0 };
                    DWORD uLen = 256;
                    if (!GetUserNameW(curUser, &uLen)) {
                        GetEnvironmentVariableW(L"USERNAME", curUser, 256);
                    }
                    std::wstring initUserScript = L"window.__WINDOWS_USER__ = '" + std::wstring(curUser) + L"';";
                    m_webview->ExecuteScript(initUserScript.c_str(), nullptr);

                    m_isReady = true;
                    if (m_onReady) {
                        m_onReady();
                    }
                    return S_OK;
                }).Get());
    }

    bool Initialize(HWND hWnd, const std::wstring& initialUrl, std::function<void(const std::wstring&)> onMessage, std::function<void()> onReady = nullptr) {
        m_hWnd = hWnd;
        m_onMessage = onMessage;
        m_onReady = onReady;

        m_usingVpak = VpakLoader::LoadFromEmbeddedResource();

        WCHAR appData[MAX_PATH] = { 0 };
        GetEnvironmentVariableW(L"LOCALAPPDATA", appData, MAX_PATH);
        std::wstring appDir = std::wstring(appData) + L"\\VortexOptimizer";
        std::wstring userDataFolder = appDir + L"\\WebView2Data";
        CreateDirectoryW(appDir.c_str(), nullptr);
        CreateDirectoryW(userDataFolder.c_str(), nullptr);

        WCHAR exePath[MAX_PATH] = { 0 };
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring dir(exePath);
        size_t pos = dir.find_last_of(L"\\/");
        if (pos != std::string::npos) dir = dir.substr(0, pos);
        std::wstring loaderPath = dir + L"\\WebView2Loader.dll";

        m_hLoader = LoadLibraryW(loaderPath.c_str());
        if (!m_hLoader) m_hLoader = LoadLibraryW(L"WebView2Loader.dll");
        if (!m_hLoader) m_hLoader = LoadEmbeddedWebView2Loader(appDir);

        if (!m_hLoader) {
            return false;
        }

        auto pfnCreate = (PFN_CreateCoreWebView2EnvironmentWithOptions)GetProcAddress(m_hLoader, "CreateCoreWebView2EnvironmentWithOptions");
        if (!pfnCreate) {
            return false;
        }

        HRESULT hr = pfnCreate(nullptr, userDataFolder.c_str(), nullptr,
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                [this, initialUrl, pfnCreate](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                    if (FAILED(result) || !env) {
                        pfnCreate(nullptr, nullptr, nullptr,
                            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                                [this, initialUrl](HRESULT res2, ICoreWebView2Environment* env2) -> HRESULT {
                                    if (FAILED(res2) || !env2) return res2;
                                    SetupController(env2, initialUrl);
                                    return S_OK;
                                }).Get());
                        return result;
                    }

                    SetupController(env, initialUrl);
                    return S_OK;
                }).Get());

        return SUCCEEDED(hr);
    }

    void Resize() {
        if (!m_controller || !m_hWnd) return;
        RECT bounds;
        GetClientRect(m_hWnd, &bounds);
        if (bounds.right <= 0 || bounds.bottom <= 0) {
            bounds.left = 0;
            bounds.top = 0;
            bounds.right = 1260;
            bounds.bottom = 780;
        }
        m_controller->put_Bounds(bounds);
        m_controller->put_IsVisible(TRUE);
    }

    void PostJson(const std::wstring& json) {
        if (m_webview) {
            m_webview->PostWebMessageAsJson(json.c_str());
        }
    }
};
