#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "Config.h"
#include "ShaderSources.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace vortex::payload {

// OpenGL constants & types (self-contained so no glew/glext dependency needed)
using GLenum = unsigned int;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLint = int;
using GLuint = unsigned int;
using GLsizei = int;
using GLfloat = float;
using GLchar = char;
using GLsizeiptr = ptrdiff_t;

static constexpr GLenum kGL_NO_ERROR = 0;
static constexpr GLenum kGL_TRUE = 1;
static constexpr GLenum kGL_FALSE = 0;
static constexpr GLenum kGL_TEXTURE_2D = 0x0DE1;
static constexpr GLenum kGL_TEXTURE0 = 0x84C0;
static constexpr GLenum kGL_RGBA = 0x1908;
static constexpr GLenum kGL_RGBA8 = 0x8058;
static constexpr GLenum kGL_UNSIGNED_BYTE = 0x1401;
static constexpr GLenum kGL_FLOAT = 0x1406;
static constexpr GLenum kGL_LINEAR = 0x2601;
static constexpr GLenum kGL_CLAMP_TO_EDGE = 0x812F;
static constexpr GLenum kGL_TEXTURE_MIN_FILTER = 0x2801;
static constexpr GLenum kGL_TEXTURE_MAG_FILTER = 0x2800;
static constexpr GLenum kGL_TEXTURE_WRAP_S = 0x2802;
static constexpr GLenum kGL_TEXTURE_WRAP_T = 0x2803;
static constexpr GLenum kGL_TRIANGLE_STRIP = 0x0005;
static constexpr GLenum kGL_VERTEX_SHADER = 0x8B31;
static constexpr GLenum kGL_FRAGMENT_SHADER = 0x8B30;
static constexpr GLenum kGL_COMPILE_STATUS = 0x8B81;
static constexpr GLenum kGL_LINK_STATUS = 0x8B82;
static constexpr GLenum kGL_FRAMEBUFFER = 0x8D40;
static constexpr GLenum kGL_READ_FRAMEBUFFER = 0x8CA8;
static constexpr GLenum kGL_DRAW_FRAMEBUFFER = 0x8CA9;
static constexpr GLenum kGL_COLOR_ATTACHMENT0 = 0x8CE0;
static constexpr GLenum kGL_FRAMEBUFFER_COMPLETE = 0x8CD5;
static constexpr GLenum kGL_ARRAY_BUFFER = 0x8892;
static constexpr GLenum kGL_STATIC_DRAW = 0x88E4;
static constexpr GLenum kGL_BACK = 0x0405;
static constexpr GLenum kGL_VENDOR = 0x1F00;
static constexpr GLenum kGL_RENDERER = 0x1F01;
static constexpr GLenum kGL_VERSION = 0x1F02;
static constexpr GLenum kGL_SHADING_LANGUAGE_VERSION = 0x8B8C;
static constexpr GLenum kGL_MAJOR_VERSION = 0x821B;
static constexpr GLenum kGL_CONTEXT_PROFILE_MASK = 0x9126;
static constexpr GLenum kGL_CONTEXT_CORE_PROFILE_BIT = 0x00000001;
static constexpr GLenum kGL_VIEWPORT = 0x0BA2;
static constexpr GLenum kGL_SCISSOR_BOX = 0x0C10;
static constexpr GLenum kGL_SCISSOR_TEST = 0x0C11;
static constexpr GLenum kGL_BLEND = 0x0BE2;
static constexpr GLenum kGL_DEPTH_TEST = 0x0B71;
static constexpr GLenum kGL_STENCIL_TEST = 0x0B90;
static constexpr GLenum kGL_CULL_FACE = 0x0B44;
static constexpr GLenum kGL_FRAMEBUFFER_SRGB = 0x8DB9;
static constexpr GLenum kGL_COLOR_WRITEMASK = 0x0C23;
static constexpr GLenum kGL_CURRENT_PROGRAM = 0x8B8D;
static constexpr GLenum kGL_VERTEX_ARRAY_BINDING = 0x85B5;
static constexpr GLenum kGL_ARRAY_BUFFER_BINDING = 0x8894;
static constexpr GLenum kGL_ACTIVE_TEXTURE = 0x84E0;
static constexpr GLenum kGL_TEXTURE_BINDING_2D = 0x8069;
static constexpr GLenum kGL_SAMPLER_BINDING = 0x8919;
static constexpr GLenum kGL_FRAMEBUFFER_BINDING = 0x8CA6;
static constexpr GLenum kGL_READ_FRAMEBUFFER_BINDING = 0x8CAA;
static constexpr GLenum kGL_DRAW_FRAMEBUFFER_BINDING = 0x8CA6;

struct GlProcs {
    bool isEgl = false;
    bool resolved = false;

    void (APIENTRY* pglGetIntegerv)(GLenum, GLint*) = nullptr;
    void (APIENTRY* pglGetBooleanv)(GLenum, GLboolean*) = nullptr;
    GLboolean (APIENTRY* pglIsEnabled)(GLenum) = nullptr;
    const unsigned char* (APIENTRY* pglGetString)(GLenum) = nullptr;
    GLenum (APIENTRY* pglGetError)() = nullptr;
    void (APIENTRY* pglEnable)(GLenum) = nullptr;
    void (APIENTRY* pglDisable)(GLenum) = nullptr;
    void (APIENTRY* pglColorMask)(GLboolean, GLboolean, GLboolean, GLboolean) = nullptr;
    void (APIENTRY* pglViewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (APIENTRY* pglScissor)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (APIENTRY* pglGenTextures)(GLsizei, GLuint*) = nullptr;
    void (APIENTRY* pglDeleteTextures)(GLsizei, const GLuint*) = nullptr;
    void (APIENTRY* pglBindTexture)(GLenum, GLuint) = nullptr;
    void (APIENTRY* pglTexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void (APIENTRY* pglTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void (APIENTRY* pglCopyTexSubImage2D)(GLenum, GLint, GLint, GLint, GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (APIENTRY* pglDrawArrays)(GLenum, GLint, GLsizei) = nullptr;
    void (APIENTRY* pglReadBuffer)(GLenum) = nullptr;

    // Extensions / GL2+ / ES2+
    void (APIENTRY* pglActiveTexture)(GLenum) = nullptr;
    void (APIENTRY* pglBindSampler)(GLuint, GLuint) = nullptr;
    GLuint (APIENTRY* pglCreateShader)(GLenum) = nullptr;
    void (APIENTRY* pglShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void (APIENTRY* pglCompileShader)(GLuint) = nullptr;
    void (APIENTRY* pglGetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void (APIENTRY* pglGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void (APIENTRY* pglDeleteShader)(GLuint) = nullptr;
    GLuint (APIENTRY* pglCreateProgram)() = nullptr;
    void (APIENTRY* pglAttachShader)(GLuint, GLuint) = nullptr;
    void (APIENTRY* pglBindAttribLocation)(GLuint, GLuint, const GLchar*) = nullptr;
    void (APIENTRY* pglLinkProgram)(GLuint) = nullptr;
    void (APIENTRY* pglGetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void (APIENTRY* pglGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void (APIENTRY* pglDeleteProgram)(GLuint) = nullptr;
    void (APIENTRY* pglUseProgram)(GLuint) = nullptr;
    GLint (APIENTRY* pglGetUniformLocation)(GLuint, const GLchar*) = nullptr;
    void (APIENTRY* pglUniform1i)(GLint, GLint) = nullptr;
    void (APIENTRY* pglUniform1f)(GLint, GLfloat) = nullptr;
    void (APIENTRY* pglUniform2f)(GLint, GLfloat, GLfloat) = nullptr;

    void (APIENTRY* pglGenFramebuffers)(GLsizei, GLuint*) = nullptr;
    void (APIENTRY* pglDeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
    void (APIENTRY* pglBindFramebuffer)(GLenum, GLuint) = nullptr;
    void (APIENTRY* pglFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
    GLenum (APIENTRY* pglCheckFramebufferStatus)(GLenum) = nullptr;

    void (APIENTRY* pglGenVertexArrays)(GLsizei, GLuint*) = nullptr;
    void (APIENTRY* pglDeleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
    void (APIENTRY* pglBindVertexArray)(GLuint) = nullptr;

    void (APIENTRY* pglGenBuffers)(GLsizei, GLuint*) = nullptr;
    void (APIENTRY* pglDeleteBuffers)(GLsizei, const GLuint*) = nullptr;
    void (APIENTRY* pglBindBuffer)(GLenum, GLuint) = nullptr;
    void (APIENTRY* pglBufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
    void (APIENTRY* pglVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    void (APIENTRY* pglEnableVertexAttribArray)(GLuint) = nullptr;
    void (APIENTRY* pglDisableVertexAttribArray)(GLuint) = nullptr;

    bool Resolve(bool useEgl) {
        isEgl = useEgl;
        HMODULE hMod = GetModuleHandleW(useEgl ? L"libGLESv2.dll" : L"opengl32.dll");
        if (!hMod) return false;

        using PFN_wglGetProcAddress = void* (WINAPI*)(const char*);
        using PFN_eglGetProcAddress = void* (WINAPI*)(const char*);
        PFN_wglGetProcAddress wglGPA = nullptr;
        PFN_eglGetProcAddress eglGPA = nullptr;

        if (useEgl) {
            HMODULE hEgl = GetModuleHandleW(L"libEGL.dll");
            if (hEgl) eglGPA = reinterpret_cast<PFN_eglGetProcAddress>(GetProcAddress(hEgl, "eglGetProcAddress"));
        } else {
            wglGPA = reinterpret_cast<PFN_wglGetProcAddress>(GetProcAddress(hMod, "wglGetProcAddress"));
        }

        auto getFn = [&](const char* name) -> void* {
            if (useEgl) {
                void* p = reinterpret_cast<void*>(GetProcAddress(hMod, name));
                if (!p && eglGPA) p = eglGPA(name);
                return p;
            } else {
                void* p = wglGPA ? wglGPA(name) : nullptr;
                // wglGetProcAddress returns 0, 1, 2, 3, or -1 on failure for GL 1.x symbols
                uintptr_t pv = reinterpret_cast<uintptr_t>(p);
                if (pv == 0 || pv == 1 || pv == 2 || pv == 3 || pv == static_cast<uintptr_t>(-1)) {
                    p = reinterpret_cast<void*>(GetProcAddress(hMod, name));
                }
                return p;
            }
        };

        auto load = [&](auto& dst, const char* name, const char* fallbackExt = nullptr) {
            void* p = getFn(name);
            if (!p && fallbackExt) p = getFn(fallbackExt);
            dst = reinterpret_cast<std::remove_reference_t<decltype(dst)>>(p);
        };

        load(pglGetIntegerv, "glGetIntegerv");
        load(pglGetBooleanv, "glGetBooleanv");
        load(pglIsEnabled, "glIsEnabled");
        load(pglGetString, "glGetString");
        load(pglGetError, "glGetError");
        load(pglEnable, "glEnable");
        load(pglDisable, "glDisable");
        load(pglColorMask, "glColorMask");
        load(pglViewport, "glViewport");
        load(pglScissor, "glScissor");
        load(pglGenTextures, "glGenTextures");
        load(pglDeleteTextures, "glDeleteTextures");
        load(pglBindTexture, "glBindTexture");
        load(pglTexParameteri, "glTexParameteri");
        load(pglTexImage2D, "glTexImage2D");
        load(pglCopyTexSubImage2D, "glCopyTexSubImage2D");
        load(pglDrawArrays, "glDrawArrays");
        load(pglReadBuffer, "glReadBuffer");

        load(pglActiveTexture, "glActiveTexture", "glActiveTextureARB");
        load(pglBindSampler, "glBindSampler");
        load(pglCreateShader, "glCreateShader", "glCreateShaderObjectARB");
        load(pglShaderSource, "glShaderSource");
        load(pglCompileShader, "glCompileShader");
        load(pglGetShaderiv, "glGetShaderiv");
        load(pglGetShaderInfoLog, "glGetShaderInfoLog");
        load(pglDeleteShader, "glDeleteShader");
        load(pglCreateProgram, "glCreateProgram");
        load(pglAttachShader, "glAttachShader");
        load(pglBindAttribLocation, "glBindAttribLocation");
        load(pglLinkProgram, "glLinkProgram");
        load(pglGetProgramiv, "glGetProgramiv");
        load(pglGetProgramInfoLog, "glGetProgramInfoLog");
        load(pglDeleteProgram, "glDeleteProgram");
        load(pglUseProgram, "glUseProgram");
        load(pglGetUniformLocation, "glGetUniformLocation");
        load(pglUniform1i, "glUniform1i");
        load(pglUniform1f, "glUniform1f");
        load(pglUniform2f, "glUniform2f");

        load(pglGenFramebuffers, "glGenFramebuffers", "glGenFramebuffersEXT");
        load(pglDeleteFramebuffers, "glDeleteFramebuffers", "glDeleteFramebuffersEXT");
        load(pglBindFramebuffer, "glBindFramebuffer", "glBindFramebufferEXT");
        load(pglFramebufferTexture2D, "glFramebufferTexture2D", "glFramebufferTexture2DEXT");
        load(pglCheckFramebufferStatus, "glCheckFramebufferStatus", "glCheckFramebufferStatusEXT");

        load(pglGenVertexArrays, "glGenVertexArrays", "glGenVertexArraysOES");
        load(pglDeleteVertexArrays, "glDeleteVertexArrays", "glDeleteVertexArraysOES");
        load(pglBindVertexArray, "glBindVertexArray", "glBindVertexArrayOES");

        load(pglGenBuffers, "glGenBuffers", "glGenBuffersARB");
        load(pglDeleteBuffers, "glDeleteBuffers", "glDeleteBuffersARB");
        load(pglBindBuffer, "glBindBuffer", "glBindBufferARB");
        load(pglBufferData, "glBufferData", "glBufferDataARB");
        load(pglVertexAttribPointer, "glVertexAttribPointer");
        load(pglEnableVertexAttribArray, "glEnableVertexAttribArray");
        load(pglDisableVertexAttribArray, "glDisableVertexAttribArray");

        resolved = pglViewport && pglGenTextures && pglBindTexture && pglCopyTexSubImage2D &&
                   pglCreateShader && pglCreateProgram && pglUseProgram &&
                   pglGenFramebuffers && pglBindFramebuffer && pglFramebufferTexture2D &&
                   pglCheckFramebufferStatus && pglGenBuffers && pglBindBuffer && pglBufferData &&
                   pglVertexAttribPointer && pglEnableVertexAttribArray && pglDrawArrays &&
                   pglActiveTexture;
        return resolved;
    }
};

struct ShaderProgramInfo {
    GLuint prog = 0;
    GLint uTexA = -1, uTexB = -1, uMixB = -1;
    GLint uCurTex = -1, uPrevTex = -1, uPrevFlowTex = -1, uAccumTex = -1, uFlowTex = -1, uBloomTex = -1, uTex = -1;
    GLint uTexel = -1, uDir = -1, uIsFlow = -1, uBlendPrev = -1;
    GLint uSat = -1, uCon = -1, uShp = -1, uWarm = -1, uBloom = -1, uLift = -1;
    GLint uMblur = -1, uVig = -1, uHdr = -1, uAmb = -1, uFpsScale = -1;
};

struct ScopedGlState {
    const GlProcs* g = nullptr;
    GLint drawFbo = 0, readFbo = 0;
    GLint vp[4]{};
    GLint scissorBox[4]{};
    GLboolean scissorTest = 0, blend = 0, depth = 0, stencil = 0, cull = 0, srgb = 0;
    bool hasSrgb = false;
    GLboolean colorMask[4]{ 1, 1, 1, 1 };
    GLint program = 0, vao = 0, arrayBuf = 0, activeTex = kGL_TEXTURE0;
    GLint tex2D[4]{};
    GLint sampler[4]{};
    bool hasSampler = false;
    bool hasVao = false;

    void Save(const GlProcs& gl) {
        g = &gl;
        ClearErr();
        if (g->pglGetIntegerv) {
            g->pglGetIntegerv(kGL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
            g->pglGetIntegerv(kGL_READ_FRAMEBUFFER_BINDING, &readFbo);
            if (g->pglGetError && g->pglGetError() != kGL_NO_ERROR) {
                g->pglGetIntegerv(kGL_FRAMEBUFFER_BINDING, &drawFbo);
                readFbo = drawFbo;
                ClearErr();
            }
            g->pglGetIntegerv(kGL_VIEWPORT, vp);
            g->pglGetIntegerv(kGL_SCISSOR_BOX, scissorBox);
            g->pglGetIntegerv(kGL_CURRENT_PROGRAM, &program);
            g->pglGetIntegerv(kGL_ARRAY_BUFFER_BINDING, &arrayBuf);
            g->pglGetIntegerv(kGL_ACTIVE_TEXTURE, &activeTex);
            if (g->pglBindVertexArray) {
                g->pglGetIntegerv(kGL_VERTEX_ARRAY_BINDING, &vao);
                hasVao = (g->pglGetError() == kGL_NO_ERROR);
                ClearErr();
            }
            for (int u = 0; u < 4; ++u) {
                g->pglActiveTexture(kGL_TEXTURE0 + u);
                g->pglGetIntegerv(kGL_TEXTURE_BINDING_2D, &tex2D[u]);
                if (g->pglBindSampler) {
                    g->pglGetIntegerv(kGL_SAMPLER_BINDING, &sampler[u]);
                    if (g->pglGetError() == kGL_NO_ERROR) hasSampler = true;
                    else ClearErr();
                    g->pglBindSampler(u, 0);
                }
            }
            g->pglActiveTexture(static_cast<GLenum>(activeTex));
        }
        if (g->pglIsEnabled) {
            scissorTest = g->pglIsEnabled(kGL_SCISSOR_TEST);
            blend = g->pglIsEnabled(kGL_BLEND);
            depth = g->pglIsEnabled(kGL_DEPTH_TEST);
            stencil = g->pglIsEnabled(kGL_STENCIL_TEST);
            cull = g->pglIsEnabled(kGL_CULL_FACE);
            srgb = g->pglIsEnabled(kGL_FRAMEBUFFER_SRGB);
            hasSrgb = (g->pglGetError() == kGL_NO_ERROR);
            ClearErr();
        }
        if (g->pglGetBooleanv) {
            g->pglGetBooleanv(kGL_COLOR_WRITEMASK, colorMask);
        }

        // Clean slate for fullscreen quad rendering
        if (g->pglDisable) {
            g->pglDisable(kGL_SCISSOR_TEST);
            g->pglDisable(kGL_BLEND);
            g->pglDisable(kGL_DEPTH_TEST);
            g->pglDisable(kGL_STENCIL_TEST);
            g->pglDisable(kGL_CULL_FACE);
            if (hasSrgb && srgb) g->pglDisable(kGL_FRAMEBUFFER_SRGB);
        }
        if (g->pglColorMask) {
            g->pglColorMask(kGL_TRUE, kGL_TRUE, kGL_TRUE, kGL_TRUE);
        }
        ClearErr();
    }

    ~ScopedGlState() {
        if (!g) return;
        ClearErr();
        if (g->pglBindFramebuffer) {
            g->pglBindFramebuffer(kGL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
            g->pglBindFramebuffer(kGL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
            if (g->pglGetError() != kGL_NO_ERROR) {
                ClearErr();
                g->pglBindFramebuffer(kGL_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
            }
        }
        if (g->pglUseProgram) g->pglUseProgram(static_cast<GLuint>(program));
        if (hasVao && g->pglBindVertexArray) g->pglBindVertexArray(static_cast<GLuint>(vao));
        if (g->pglBindBuffer) g->pglBindBuffer(kGL_ARRAY_BUFFER, static_cast<GLuint>(arrayBuf));
        for (int u = 0; u < 4; ++u) {
            g->pglActiveTexture(kGL_TEXTURE0 + u);
            g->pglBindTexture(kGL_TEXTURE_2D, static_cast<GLuint>(tex2D[u]));
            if (hasSampler && g->pglBindSampler) g->pglBindSampler(u, static_cast<GLuint>(sampler[u]));
        }
        g->pglActiveTexture(static_cast<GLenum>(activeTex));

        if (g->pglViewport) g->pglViewport(vp[0], vp[1], vp[2], vp[3]);
        if (g->pglScissor) g->pglScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
        auto setFlag = [&](GLenum cap, GLboolean val) {
            if (val) g->pglEnable(cap); else g->pglDisable(cap);
        };
        if (g->pglEnable && g->pglDisable) {
            setFlag(kGL_SCISSOR_TEST, scissorTest);
            setFlag(kGL_BLEND, blend);
            setFlag(kGL_DEPTH_TEST, depth);
            setFlag(kGL_STENCIL_TEST, stencil);
            setFlag(kGL_CULL_FACE, cull);
            if (hasSrgb) setFlag(kGL_FRAMEBUFFER_SRGB, srgb);
        }
        if (g->pglColorMask) {
            g->pglColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
        }
        ClearErr();
    }

    void ClearErr() const {
        if (g && g->pglGetError) {
            for (int i = 0; i < 8 && g->pglGetError() != kGL_NO_ERROR; ++i) {}
        }
    }
};

struct RenderTarget2D {
    GLuint tex = 0;
    GLuint fbo = 0;
    int w = 0;
    int h = 0;
};

struct ContextFxState {
    CRITICAL_SECTION ctxLock{};
    bool lockInit = false;
    uintptr_t ctxKey = 0;
    bool isEgl = false;
    HWND hwnd = nullptr;
    HWND rootHwnd = nullptr;
    bool isChildHwnd = false;
    char hwndClass[64]{};
    char hookLane[32]{};
    char glVendor[64]{};
    char glRenderer[96]{};
    char glVersion[96]{};

    GlProcs gl{};
    bool shadersReady = false;
    bool shadersFailed = false;
    GlDialect dialect = GlDialect::Desktop120;
    int failCode = 0;
    char lastErr[192]{};

    GLuint vao = 0;
    GLuint vbo = 0;

    ShaderProgramInfo progCopy{};
    ShaderProgramInfo progBright{};
    ShaderProgramInfo progBlur{};
    ShaderProgramInfo progFlow{};
    ShaderProgramInfo progComp{};

    int width = 0;
    int height = 0;
    int flowW = 0;
    int flowH = 0;
    int bloomW = 0;
    int bloomH = 0;

    GLuint srcTex = 0;
    RenderTarget2D prevFrame{};
    RenderTarget2D accum[2]{};
    int accumIdx = 0;
    RenderTarget2D flow[2]{};
    int flowIdx = 0;
    RenderTarget2D flowTemp{};
    RenderTarget2D bloom[2]{};

    bool hasHistory = false;
    bool fxAppliedLastFrame = false;
    float emaDtMs = 16.67f;

    ULONGLONG lastSwapMs = 0;
    LARGE_INTEGER lastQpc{};
    uint64_t totalSwaps = 0;
    uint64_t enhancedSwaps = 0;
    uint64_t dupPresenters = 0;
    double frameMsRing[64]{};
    int ringIdx = 0;
    int ringCount = 0;
    double lastAvgMs = 0.0;
    double lastP95Ms = 0.0;
    double lastMinMs = 0.0;
    double lastMaxMs = 0.0;

    ContextFxState() {
        InitializeCriticalSection(&ctxLock);
        lockInit = true;
    }
    ~ContextFxState() {
        if (lockInit) DeleteCriticalSection(&ctxLock);
    }
    ContextFxState(const ContextFxState&) = delete;
    ContextFxState& operator=(const ContextFxState&) = delete;
};

class GlPostManager {
public:
    static GlPostManager& Instance() {
        static GlPostManager* inst = new GlPostManager();
        return *inst;
    }

    struct SummarySnapshot {
        uint64_t totalSwaps = 0;
        uint64_t enhancedSwaps = 0;
        uint64_t activeContexts = 0;
        int primaryW = 0;
        int primaryH = 0;
        int failCode = 0;
        bool fxOk = false;
        double avgMs = 0.0;
        double p95Ms = 0.0;
        double minMs = 0.0;
        double maxMs = 0.0;
        int ringCount = 0;
        double fpsHook = 0.0;
        char lane[32]{};
        char dialect[32]{};
        char hwndClass[64]{};
        char glRenderer[96]{};
        char glVersion[96]{};
        char lastErr[192]{};
        char contextList[1024]{};
    };

    void OnPresent(void* ctxHandle, HDC hdc, HWND explicitHwnd, bool isEgl, const char* laneName, int explicitW = 0, int explicitH = 0) {
        if (!ctxHandle) return;
        const uintptr_t key = reinterpret_cast<uintptr_t>(ctxHandle);

        HWND hwnd = explicitHwnd ? explicitHwnd : (hdc ? WindowFromDC(hdc) : nullptr);
        int winW = explicitW, winH = explicitH;
        if ((winW <= 0 || winH <= 0) && hwnd && IsWindow(hwnd)) {
            RECT rc{};
            if (GetClientRect(hwnd, &rc)) {
                winW = rc.right - rc.left;
                winH = rc.bottom - rc.top;
            }
        }

        LARGE_INTEGER nowQpc{}, freqQpc{};
        QueryPerformanceCounter(&nowQpc);
        QueryPerformanceFrequency(&freqQpc);
        ULONGLONG nowMs = GetTickCount64();

        // Update stats & check whether this context is eligible for FX
        ContextFxState* st = nullptr;
        bool shouldProcessFx = false;
        float dtMs = 16.67f;

        AcquireSRWLockExclusive(&m_lock);
        auto& up = m_contexts[key];
        if (!up) {
            up = std::make_unique<ContextFxState>();
        }
        st = up.get();
        EnterCriticalSection(&st->ctxLock);
        if (st->ctxKey == 0) {
            st->ctxKey = key;
            st->isEgl = isEgl;
        }
        st->hwnd = hwnd;
        st->rootHwnd = hwnd ? GetAncestor(hwnd, GA_ROOT) : nullptr;
        st->isChildHwnd = (hwnd && st->rootHwnd && hwnd != st->rootHwnd);
        if (hwnd && IsWindow(hwnd)) {
            GetClassNameA(hwnd, st->hwndClass, sizeof(st->hwndClass));
        }
        if (laneName) {
            strncpy_s(st->hookLane, sizeof(st->hookLane), laneName, _TRUNCATE);
        }

        if (st->lastQpc.QuadPart != 0 && freqQpc.QuadPart > 0) {
            double ms = static_cast<double>(nowQpc.QuadPart - st->lastQpc.QuadPart) * 1000.0 /
                        static_cast<double>(freqQpc.QuadPart);
            if (ms > 0.05 && ms < 2000.0) {
                dtMs = static_cast<float>((std::min)(100.0, ms));
                st->frameMsRing[st->ringIdx] = ms;
                st->ringIdx = (st->ringIdx + 1) & 63;
                if (st->ringCount < 64) ++st->ringCount;
                RecomputeFrameStats(*st);
            }
        }
        st->lastQpc = nowQpc;
        st->lastSwapMs = nowMs;
        ++st->totalSwaps;

        if (!st->gl.resolved) {
            st->gl.Resolve(isEgl);
            if (st->gl.pglGetString) {
                if (const auto* v = st->gl.pglGetString(kGL_VENDOR))
                    strncpy_s(st->glVendor, sizeof(st->glVendor), reinterpret_cast<const char*>(v), _TRUNCATE);
                if (const auto* r = st->gl.pglGetString(kGL_RENDERER))
                    strncpy_s(st->glRenderer, sizeof(st->glRenderer), reinterpret_cast<const char*>(r), _TRUNCATE);
                if (const auto* ver = st->gl.pglGetString(kGL_VERSION))
                    strncpy_s(st->glVersion, sizeof(st->glVersion), reinterpret_cast<const char*>(ver), _TRUNCATE);
            }
        }

        // Determine actual backbuffer size (GetClientRect, fallback to GL_VIEWPORT if needed)
        int fbW = winW;
        int fbH = winH;
        if ((fbW < 16 || fbH < 16) && st->gl.pglGetIntegerv) {
            GLint vp[4]{};
            st->gl.pglGetIntegerv(kGL_VIEWPORT, vp);
            if (vp[2] > fbW && vp[3] > fbH) {
                fbW = vp[2];
                fbH = vp[3];
            }
        }
        st->width = fbW;
        st->height = fbH;

        // Multi-window intelligence:
        // If there is an active child GL viewport (like BlueStacks libOpenglRender SubWindow) swapping
        // within the last 1500ms with >= 240x180, avoid blurring outer parent chrome windows.
        // Otherwise process the largest active viewport (>= 160x120).
        uintptr_t preferredChildKey = 0;
        int64_t bestChildArea = 0;
        for (const auto& kv : m_contexts) {
            const auto& c = *kv.second;
            bool alive = (!c.hwnd || IsWindow(c.hwnd));
            if (alive && nowMs - c.lastSwapMs <= 1500 && c.width >= 240 && c.height >= 180 && c.isChildHwnd) {
                int64_t area = static_cast<int64_t>(c.width) * c.height;
                if (area > bestChildArea) {
                    bestChildArea = area;
                    preferredChildKey = c.ctxKey;
                }
            }
        }

        if (fbW >= 160 && fbH >= 120) {
            if (preferredChildKey != 0) {
                shouldProcessFx = (st->ctxKey == preferredChildKey);
            } else {
                shouldProcessFx = true;
            }
        }
        ReleaseSRWLockExclusive(&m_lock);

        if (!shouldProcessFx) {
            st->fxAppliedLastFrame = false;
            LeaveCriticalSection(&st->ctxLock);
            return;
        }

        VisualConfig cfg = ConfigStore::Instance().GetSnapshot(true);
        if (!cfg.ShouldEnhance()) {
            st->fxAppliedLastFrame = false;
            LeaveCriticalSection(&st->ctxLock);
            return;
        }

        if (ApplyPostFx(*st, cfg, fbW, fbH, dtMs)) {
            st->fxAppliedLastFrame = true;
            ++st->enhancedSwaps;
        } else {
            st->fxAppliedLastFrame = false;
        }
        LeaveCriticalSection(&st->ctxLock);
    }

    SummarySnapshot BuildSummary() {
        SummarySnapshot out{};
        ULONGLONG nowMs = GetTickCount64();

        AcquireSRWLockShared(&m_lock);
        const ContextFxState* best = nullptr;
        int64_t bestScore = -1;
        char listBuf[1024]{};
        size_t pos = 0;

        for (const auto& kv : m_contexts) {
            const auto& c = *kv.second;
            out.totalSwaps += c.totalSwaps;
            out.enhancedSwaps += c.enhancedSwaps;
            bool alive = (!c.hwnd || IsWindow(c.hwnd));
            if (alive && nowMs - c.lastSwapMs <= 3000) {
                ++out.activeContexts;
            }

            int64_t area = static_cast<int64_t>(c.width) * c.height;
            int64_t aliveBonus = alive ? 50000000000LL : 0LL;
            int64_t recencyBonus = (nowMs - c.lastSwapMs <= 1500) ? 10000000000LL : 0LL;
            int64_t childBonus = c.isChildHwnd ? 1000000000LL : 0LL;
            int64_t fxBonus = c.fxAppliedLastFrame ? 5000000000LL : 0LL;
            int64_t score = aliveBonus + recencyBonus + fxBonus + childBonus + area;
            if (score > bestScore) {
                bestScore = score;
                best = &c;
            }

            if (pos + 180 < sizeof(listBuf)) {
                int n = snprintf(listBuf + pos, sizeof(listBuf) - pos,
                                 "[ctx=%p %s %s %dx%d child=%d alive=%d swaps=%llu fx=%d fail=%d cls=%s] ",
                                 reinterpret_cast<void*>(c.ctxKey),
                                 c.hookLane[0] ? c.hookLane : "gl",
                                 DialectName(c.dialect),
                                 c.width, c.height, c.isChildHwnd ? 1 : 0, alive ? 1 : 0,
                                 static_cast<unsigned long long>(c.totalSwaps),
                                 c.fxAppliedLastFrame ? 1 : 0, c.failCode, c.hwndClass);
                if (n > 0) pos += static_cast<size_t>(n);
            }
        }

        if (best) {
            out.primaryW = best->width;
            out.primaryH = best->height;
            out.failCode = best->failCode;
            out.fxOk = (best->shadersReady && best->failCode == 0 &&
                        (best->fxAppliedLastFrame || best->enhancedSwaps > 0));
            out.avgMs = best->lastAvgMs;
            out.p95Ms = best->lastP95Ms;
            out.minMs = best->lastMinMs;
            out.maxMs = best->lastMaxMs;
            out.ringCount = best->ringCount;
            out.fpsHook = (best->lastAvgMs > 0.05) ? (1000.0 / best->lastAvgMs) : 0.0;
            strncpy_s(out.lane, sizeof(out.lane), best->hookLane, _TRUNCATE);
            strncpy_s(out.dialect, sizeof(out.dialect), DialectName(best->dialect), _TRUNCATE);
            strncpy_s(out.hwndClass, sizeof(out.hwndClass), best->hwndClass, _TRUNCATE);
            strncpy_s(out.glRenderer, sizeof(out.glRenderer), best->glRenderer, _TRUNCATE);
            strncpy_s(out.glVersion, sizeof(out.glVersion), best->glVersion, _TRUNCATE);
            strncpy_s(out.lastErr, sizeof(out.lastErr), best->lastErr, _TRUNCATE);
        }
        strncpy_s(out.contextList, sizeof(out.contextList), listBuf, _TRUNCATE);
        ReleaseSRWLockShared(&m_lock);
        return out;
    }

    bool HasRecentChildGlViewport() {
        ULONGLONG nowMs = GetTickCount64();
        AcquireSRWLockShared(&m_lock);
        bool found = false;
        for (const auto& kv : m_contexts) {
            const auto& c = *kv.second;
            bool alive = (!c.hwnd || IsWindow(c.hwnd));
            if (alive && nowMs - c.lastSwapMs <= 2000 && c.width >= 240 && c.height >= 180 && c.isChildHwnd) {
                found = true;
                break;
            }
        }
        ReleaseSRWLockShared(&m_lock);
        return found;
    }

private:
    GlPostManager() {
        InitializeSRWLock(&m_lock);
    }

    static void RecomputeFrameStats(ContextFxState& st) {
        if (st.ringCount <= 0) return;
        double vals[64]{};
        double sum = 0.0;
        double mn = 1e9, mx = 0.0;
        for (int i = 0; i < st.ringCount; ++i) {
            double v = st.frameMsRing[i];
            vals[i] = v;
            sum += v;
            if (v < mn) mn = v;
            if (v > mx) mx = v;
        }
        std::sort(vals, vals + st.ringCount);
        int idx95 = (std::max)(0, (std::min)(st.ringCount - 1, (st.ringCount * 95) / 100));
        st.lastAvgMs = sum / st.ringCount;
        st.lastP95Ms = vals[idx95];
        st.lastMinMs = mn;
        st.lastMaxMs = mx;
    }

    static bool CompileShader(const GlProcs& gl, GLenum type, const std::string& src, GLuint& outShader, char* errBuf, size_t errCap) {
        GLuint sh = gl.pglCreateShader(type);
        if (!sh) return false;
        const GLchar* p = src.c_str();
        GLint len = static_cast<GLint>(src.size());
        gl.pglShaderSource(sh, 1, &p, &len);
        gl.pglCompileShader(sh);
        GLint ok = 0;
        gl.pglGetShaderiv(sh, kGL_COMPILE_STATUS, &ok);
        if (!ok) {
            if (errBuf && errCap > 0 && gl.pglGetShaderInfoLog) {
                GLsizei written = 0;
                gl.pglGetShaderInfoLog(sh, static_cast<GLsizei>(errCap - 1), &written, errBuf);
                errBuf[errCap - 1] = '\0';
            }
            gl.pglDeleteShader(sh);
            return false;
        }
        outShader = sh;
        return true;
    }

    static bool BuildProgram(const GlProcs& gl, const std::string& vsSrc, const std::string& fsSrc,
                             ShaderProgramInfo& out, char* errBuf, size_t errCap) {
        GLuint vs = 0, fs = 0;
        if (!CompileShader(gl, kGL_VERTEX_SHADER, vsSrc, vs, errBuf, errCap)) return false;
        if (!CompileShader(gl, kGL_FRAGMENT_SHADER, fsSrc, fs, errBuf, errCap)) {
            gl.pglDeleteShader(vs);
            return false;
        }
        GLuint p = gl.pglCreateProgram();
        if (!p) {
            gl.pglDeleteShader(vs);
            gl.pglDeleteShader(fs);
            return false;
        }
        gl.pglAttachShader(p, vs);
        gl.pglAttachShader(p, fs);
        if (gl.pglBindAttribLocation) {
            gl.pglBindAttribLocation(p, 0, "aPos");
            gl.pglBindAttribLocation(p, 1, "aUV");
        }
        gl.pglLinkProgram(p);
        gl.pglDeleteShader(vs);
        gl.pglDeleteShader(fs);

        GLint linked = 0;
        gl.pglGetProgramiv(p, kGL_LINK_STATUS, &linked);
        if (!linked) {
            if (errBuf && errCap > 0 && gl.pglGetProgramInfoLog) {
                GLsizei written = 0;
                gl.pglGetProgramInfoLog(p, static_cast<GLsizei>(errCap - 1), &written, errBuf);
                errBuf[errCap - 1] = '\0';
            }
            gl.pglDeleteProgram(p);
            return false;
        }

        out = {};
        out.prog = p;
        auto loc = [&](const char* u) { return gl.pglGetUniformLocation(p, u); };
        out.uTexA = loc("uTexA");
        out.uTexB = loc("uTexB");
        out.uMixB = loc("uMixB");
        out.uCurTex = loc("uCurTex");
        out.uPrevTex = loc("uPrevTex");
        out.uPrevFlowTex = loc("uPrevFlowTex");
        out.uAccumTex = loc("uAccumTex");
        out.uFlowTex = loc("uFlowTex");
        out.uBloomTex = loc("uBloomTex");
        out.uTex = loc("uTex");
        out.uTexel = loc("uTexel");
        out.uDir = loc("uDir");
        out.uIsFlow = loc("uIsFlow");
        out.uBlendPrev = loc("uBlendPrev");
        out.uSat = loc("uSat");
        out.uCon = loc("uCon");
        out.uShp = loc("uShp");
        out.uWarm = loc("uWarm");
        out.uBloom = loc("uBloom");
        out.uLift = loc("uLift");
        out.uMblur = loc("uMblur");
        out.uVig = loc("uVig");
        out.uHdr = loc("uHdr");
        out.uAmb = loc("uAmb");
        out.uFpsScale = loc("uFpsScale");
        return true;
    }

    static bool EnsureShaders(ContextFxState& st) {
        if (st.shadersReady) return true;
        if (st.shadersFailed) return false;
        const GlProcs& gl = st.gl;
        if (!gl.resolved) {
            st.failCode = 1;
            strcpy_s(st.lastErr, "Missing required OpenGL entry points");
            st.shadersFailed = true;
            return false;
        }

        // Order candidate dialects from context inspection
        GlDialect order[4] = { GlDialect::Desktop120, GlDialect::Desktop150Core, GlDialect::Gles3_300, GlDialect::Gles2_100 };
        bool looksEs = (std::strstr(st.glVersion, "OpenGL ES") != nullptr);
        if (!looksEs && gl.pglGetString) {
            if (const auto* sl = gl.pglGetString(kGL_SHADING_LANGUAGE_VERSION)) {
                if (std::strstr(reinterpret_cast<const char*>(sl), "GLSL ES") != nullptr) looksEs = true;
            }
        }
        if (looksEs) {
            order[0] = GlDialect::Gles3_300;
            order[1] = GlDialect::Gles2_100;
            order[2] = GlDialect::Desktop150Core;
            order[3] = GlDialect::Desktop120;
        } else {
            GLint majorVer = 0, profileMask = 0;
            if (gl.pglGetIntegerv) {
                gl.pglGetIntegerv(kGL_MAJOR_VERSION, &majorVer);
                gl.pglGetIntegerv(kGL_CONTEXT_PROFILE_MASK, &profileMask);
                while (gl.pglGetError && gl.pglGetError() != kGL_NO_ERROR) {}
            }
            if ((profileMask & kGL_CONTEXT_CORE_PROFILE_BIT) != 0 || majorVer >= 3) {
                order[0] = GlDialect::Desktop150Core;
                order[1] = GlDialect::Desktop120;
                order[2] = GlDialect::Gles3_300;
                order[3] = GlDialect::Gles2_100;
            }
        }

        auto destroyAll = [&]() {
            auto delP = [&](ShaderProgramInfo& s) {
                if (s.prog) { gl.pglDeleteProgram(s.prog); s.prog = 0; }
            };
            delP(st.progCopy);
            delP(st.progBright);
            delP(st.progBlur);
            delP(st.progFlow);
            delP(st.progComp);
        };

        for (GlDialect d : order) {
            destroyAll();
            std::string vs = BuildVertexShader(d);
            char err[192]{};
            if (!BuildProgram(gl, vs, BuildBrightPassShader(d), st.progBright, err, sizeof(err))) {
                st.failCode = 11;
                strncpy_s(st.lastErr, err, _TRUNCATE);
                continue;
            }
            if (!BuildProgram(gl, vs, BuildGaussianBlurShader(d), st.progBlur, err, sizeof(err))) {
                st.failCode = 12;
                strncpy_s(st.lastErr, err, _TRUNCATE);
                continue;
            }
            if (!BuildProgram(gl, vs, BuildOpticalFlowShader(d), st.progFlow, err, sizeof(err))) {
                st.failCode = 13;
                strncpy_s(st.lastErr, err, _TRUNCATE);
                continue;
            }
            if (!BuildProgram(gl, vs, BuildCopyShader(d), st.progCopy, err, sizeof(err)) ||
                !BuildProgram(gl, vs, BuildCompositeShader(d), st.progComp, err, sizeof(err))) {
                st.failCode = 14;
                strncpy_s(st.lastErr, err, _TRUNCATE);
                continue;
            }

            st.dialect = d;
            st.failCode = 0;
            st.lastErr[0] = '\0';
            break;
        }

        if (st.failCode != 0) {
            destroyAll();
            st.shadersFailed = true;
            return false;
        }

        // Static fullscreen strip quad (aPos.xy, aUV.xy)
        static const float kQuad[16] = {
            -1.0f, -1.0f, 0.0f, 0.0f,
             1.0f, -1.0f, 1.0f, 0.0f,
            -1.0f,  1.0f, 0.0f, 1.0f,
             1.0f,  1.0f, 1.0f, 1.0f
        };
        if (gl.pglGenVertexArrays && gl.pglBindVertexArray) {
            gl.pglGenVertexArrays(1, &st.vao);
            gl.pglBindVertexArray(st.vao);
        }
        gl.pglGenBuffers(1, &st.vbo);
        gl.pglBindBuffer(kGL_ARRAY_BUFFER, st.vbo);
        gl.pglBufferData(kGL_ARRAY_BUFFER, sizeof(kQuad), kQuad, kGL_STATIC_DRAW);
        if (st.vao) {
            gl.pglEnableVertexAttribArray(0);
            gl.pglVertexAttribPointer(0, 2, kGL_FLOAT, kGL_FALSE, 4 * sizeof(float), nullptr);
            gl.pglEnableVertexAttribArray(1);
            gl.pglVertexAttribPointer(1, 2, kGL_FLOAT, kGL_FALSE, 4 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));
        }

        st.shadersReady = true;
        return true;
    }

    static GLuint CreateTex2D(const GlProcs& gl, int w, int h) {
        GLuint t = 0;
        gl.pglGenTextures(1, &t);
        gl.pglBindTexture(kGL_TEXTURE_2D, t);
        gl.pglTexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_MIN_FILTER, kGL_LINEAR);
        gl.pglTexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_MAG_FILTER, kGL_LINEAR);
        gl.pglTexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_WRAP_S, kGL_CLAMP_TO_EDGE);
        gl.pglTexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_WRAP_T, kGL_CLAMP_TO_EDGE);
        GLenum internalFmt = gl.isEgl ? kGL_RGBA : kGL_RGBA8;
        gl.pglTexImage2D(kGL_TEXTURE_2D, 0, internalFmt, w, h, 0, kGL_RGBA, kGL_UNSIGNED_BYTE, nullptr);
        if (gl.pglGetError && gl.pglGetError() != kGL_NO_ERROR) {
            gl.pglTexImage2D(kGL_TEXTURE_2D, 0, kGL_RGBA, w, h, 0, kGL_RGBA, kGL_UNSIGNED_BYTE, nullptr);
        }
        return t;
    }

    static bool EnsureRT(const GlProcs& gl, RenderTarget2D& rt, int w, int h) {
        if (rt.w == w && rt.h == h && rt.tex && rt.fbo) return true;
        if (rt.fbo) { gl.pglDeleteFramebuffers(1, &rt.fbo); rt.fbo = 0; }
        if (rt.tex) { gl.pglDeleteTextures(1, &rt.tex); rt.tex = 0; }
        rt.tex = CreateTex2D(gl, w, h);
        gl.pglGenFramebuffers(1, &rt.fbo);
        gl.pglBindFramebuffer(kGL_FRAMEBUFFER, rt.fbo);
        gl.pglFramebufferTexture2D(kGL_FRAMEBUFFER, kGL_COLOR_ATTACHMENT0, kGL_TEXTURE_2D, rt.tex, 0);
        GLenum status = gl.pglCheckFramebufferStatus(kGL_FRAMEBUFFER);
        if (status != kGL_FRAMEBUFFER_COMPLETE) {
            return false;
        }
        rt.w = w;
        rt.h = h;
        return true;
    }

    static bool EnsureTargets(ContextFxState& st, int w, int h, bool needHistory, bool needBloom) {
        const GlProcs& gl = st.gl;
        bool resized = (st.width != w || st.height != h || st.srcTex == 0 ||
                        st.prevFrame.w != w || st.prevFrame.h != h);
        if (resized) {
            if (st.srcTex) { gl.pglDeleteTextures(1, &st.srcTex); st.srcTex = 0; }
            st.srcTex = CreateTex2D(gl, w, h);
            st.width = w;
            st.height = h;
            st.hasHistory = false;
        }

        if (needHistory) {
            int fw = (std::max)(32, w / 6);
            int fh = (std::max)(32, h / 6);
            if (!EnsureRT(gl, st.prevFrame, w, h) ||
                !EnsureRT(gl, st.flow[0], fw, fh) ||
                !EnsureRT(gl, st.flow[1], fw, fh) ||
                !EnsureRT(gl, st.flowTemp, fw, fh)) {
                st.failCode = 20;
                strcpy_s(st.lastErr, "Framebuffer incomplete for motion history");
                return false;
            }
            st.flowW = fw;
            st.flowH = fh;
        }

        if (needBloom) {
            int bw = (std::max)(32, w / 4);
            int bh = (std::max)(32, h / 4);
            if (!EnsureRT(gl, st.bloom[0], bw, bh) ||
                !EnsureRT(gl, st.bloom[1], bw, bh)) {
                st.failCode = 20;
                strcpy_s(st.lastErr, "Framebuffer incomplete for bloom");
                return false;
            }
            st.bloomW = bw;
            st.bloomH = bh;
        }

        return true;
    }

    static void DrawQuad(ContextFxState& st) {
        const GlProcs& gl = st.gl;
        if (st.vao && gl.pglBindVertexArray) {
            gl.pglBindVertexArray(st.vao);
            gl.pglDrawArrays(kGL_TRIANGLE_STRIP, 0, 4);
        } else {
            gl.pglBindBuffer(kGL_ARRAY_BUFFER, st.vbo);
            gl.pglEnableVertexAttribArray(0);
            gl.pglVertexAttribPointer(0, 2, kGL_FLOAT, kGL_FALSE, 4 * sizeof(float), nullptr);
            gl.pglEnableVertexAttribArray(1);
            gl.pglVertexAttribPointer(1, 2, kGL_FLOAT, kGL_FALSE, 4 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));
            gl.pglDrawArrays(kGL_TRIANGLE_STRIP, 0, 4);
            if (gl.pglDisableVertexAttribArray) {
                gl.pglDisableVertexAttribArray(0);
                gl.pglDisableVertexAttribArray(1);
            }
        }
    }

    bool ApplyPostFx(ContextFxState& st, const VisualConfig& cfg, int w, int h, float dtMs) {
        if (!st.gl.resolved) {
            st.failCode = 1;
            return false;
        }

        ScopedGlState saved;
        saved.Save(st.gl);

        if (!EnsureShaders(st)) return false;

        const bool needMotion = (cfg.mblur > 0.001f);
        const bool needBloom = (cfg.bloom > 0.001f || cfg.amb > 0.001f);
        if (!EnsureTargets(st, w, h, needMotion, needBloom)) return false;

        const GlProcs& gl = st.gl;

        // 1. Capture default backbuffer into srcTex
        gl.pglBindFramebuffer(kGL_FRAMEBUFFER, 0);
        if (gl.pglReadBuffer && !gl.isEgl) {
            gl.pglReadBuffer(kGL_BACK);
            saved.ClearErr();
        }
        gl.pglActiveTexture(kGL_TEXTURE0);
        gl.pglBindTexture(kGL_TEXTURE_2D, st.srcTex);
        gl.pglCopyTexSubImage2D(kGL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h);

        // Initialize history on first active frame after creation/resize
        if (needMotion && !st.hasHistory) {
            gl.pglUseProgram(st.progCopy.prog);
            gl.pglUniform1i(st.progCopy.uTexA, 0);
            gl.pglUniform1f(st.progCopy.uMixB, 0.0f);
            gl.pglViewport(0, 0, w, h);
            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.prevFrame.fbo);
            DrawQuad(st);
            st.hasHistory = true;
        }

        // Smooth frame interval so frame-time spikes don't cause jerky blur length jitter
        st.emaDtMs = st.emaDtMs * 0.85f + dtMs * 0.15f;

        // 2. Optical flow pass (W/6 x H/6) with 2x wide spatial smoothing
        GLuint activeFlowTex = st.flow[st.flowIdx].tex;
        if (needMotion) {
            int nextFlowIdx = st.flowIdx ^ 1;
            float blendPrev = std::exp(-st.emaDtMs / 40.0f);
            if (cfg.smooth) blendPrev = (std::max)(0.45f, (std::min)(0.86f, blendPrev));

            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.flow[nextFlowIdx].fbo);
            gl.pglViewport(0, 0, st.flowW, st.flowH);
            gl.pglUseProgram(st.progFlow.prog);
            gl.pglActiveTexture(kGL_TEXTURE0);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.srcTex);
            gl.pglActiveTexture(kGL_TEXTURE0 + 1);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.prevFrame.tex);
            gl.pglActiveTexture(kGL_TEXTURE0 + 2);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.flow[st.flowIdx].tex);
            gl.pglUniform1i(st.progFlow.uCurTex, 0);
            gl.pglUniform1i(st.progFlow.uPrevTex, 1);
            gl.pglUniform1i(st.progFlow.uPrevFlowTex, 2);
            gl.pglUniform2f(st.progFlow.uTexel, 1.0f / static_cast<float>(w), 1.0f / static_cast<float>(h));
            gl.pglUniform1f(st.progFlow.uBlendPrev, blendPrev);
            DrawQuad(st);

            // Smooth flow vectors spatially (1 balanced energy-dilating separable pass on W/6)
            gl.pglUseProgram(st.progBlur.prog);
            gl.pglUniform1i(st.progBlur.uTex, 0);
            gl.pglUniform1f(st.progBlur.uIsFlow, 1.0f);

            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.flowTemp.fbo);
            gl.pglActiveTexture(kGL_TEXTURE0);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.flow[nextFlowIdx].tex);
            gl.pglUniform2f(st.progBlur.uDir, 1.45f / static_cast<float>(st.flowW), 0.0f);
            DrawQuad(st);

            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.flow[nextFlowIdx].fbo);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.flowTemp.tex);
            gl.pglUniform2f(st.progBlur.uDir, 0.0f, 1.45f / static_cast<float>(st.flowH));
            DrawQuad(st);

            st.flowIdx = nextFlowIdx;
            activeFlowTex = st.flow[nextFlowIdx].tex;
        }

        // 3. Bloom / ambient bright-pass + separable blur (W/4 x H/4)
        GLuint activeBloomTex = 0;
        if (needBloom) {
            gl.pglViewport(0, 0, st.bloomW, st.bloomH);
            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.bloom[0].fbo);
            gl.pglUseProgram(st.progBright.prog);
            gl.pglActiveTexture(kGL_TEXTURE0);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.srcTex);
            gl.pglUniform1i(st.progBright.uCurTex, 0);
            gl.pglUniform2f(st.progBright.uTexel, 1.0f / static_cast<float>(w), 1.0f / static_cast<float>(h));
            DrawQuad(st);

            gl.pglUseProgram(st.progBlur.prog);
            gl.pglUniform1i(st.progBlur.uTex, 0);
            gl.pglUniform1f(st.progBlur.uIsFlow, 0.0f);

            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.bloom[1].fbo);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.bloom[0].tex);
            gl.pglUniform2f(st.progBlur.uDir, 1.75f / static_cast<float>(st.bloomW), 0.0f);
            DrawQuad(st);

            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.bloom[0].fbo);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.bloom[1].tex);
            gl.pglUniform2f(st.progBlur.uDir, 0.0f, 1.75f / static_cast<float>(st.bloomH));
            DrawQuad(st);

            activeBloomTex = st.bloom[0].tex;
        }

        // 4. Composite final frame onto default backbuffer (FBO 0)
        gl.pglBindFramebuffer(kGL_FRAMEBUFFER, 0);
        gl.pglViewport(0, 0, w, h);
        gl.pglUseProgram(st.progComp.prog);
        gl.pglActiveTexture(kGL_TEXTURE0);
        gl.pglBindTexture(kGL_TEXTURE_2D, st.srcTex);
        gl.pglActiveTexture(kGL_TEXTURE0 + 1);
        gl.pglBindTexture(kGL_TEXTURE_2D, st.srcTex);
        gl.pglActiveTexture(kGL_TEXTURE0 + 2);
        gl.pglBindTexture(kGL_TEXTURE_2D, needMotion ? activeFlowTex : st.srcTex);
        gl.pglActiveTexture(kGL_TEXTURE0 + 3);
        gl.pglBindTexture(kGL_TEXTURE_2D, activeBloomTex ? activeBloomTex : st.srcTex);

        gl.pglUniform1i(st.progComp.uCurTex, 0);
        gl.pglUniform1i(st.progComp.uAccumTex, 1);
        gl.pglUniform1i(st.progComp.uFlowTex, 2);
        gl.pglUniform1i(st.progComp.uBloomTex, 3);
        gl.pglUniform2f(st.progComp.uTexel, 1.0f / static_cast<float>(w), 1.0f / static_cast<float>(h));
        gl.pglUniform1f(st.progComp.uSat, cfg.sat);
        gl.pglUniform1f(st.progComp.uCon, cfg.con);
        gl.pglUniform1f(st.progComp.uShp, cfg.shp);
        gl.pglUniform1f(st.progComp.uWarm, cfg.warm);
        gl.pglUniform1f(st.progComp.uBloom, cfg.bloom);
        gl.pglUniform1f(st.progComp.uLift, cfg.lift);
        gl.pglUniform1f(st.progComp.uMblur, cfg.mblur);
        gl.pglUniform1f(st.progComp.uVig, cfg.vig);
        gl.pglUniform1f(st.progComp.uHdr, cfg.hdr);
        gl.pglUniform1f(st.progComp.uAmb, cfg.amb);
        // Compensate gently for smaller per-frame displacement at 90-240 FPS using smoothed EMA dt
        float ratio = 16.67f / (std::max)(7.0f, st.emaDtMs);
        float fpsScale = std::pow((std::max)(0.50f, (std::min)(2.20f, ratio)), 0.65f);
        gl.pglUniform1f(st.progComp.uFpsScale, fpsScale);
        DrawQuad(st);

        // 5. Store current raw frame as previous frame for next optical-flow delta
        if (needMotion) {
            gl.pglViewport(0, 0, w, h);
            gl.pglUseProgram(st.progCopy.prog);

            gl.pglBindFramebuffer(kGL_FRAMEBUFFER, st.prevFrame.fbo);
            gl.pglActiveTexture(kGL_TEXTURE0);
            gl.pglBindTexture(kGL_TEXTURE_2D, st.srcTex);
            gl.pglUniform1i(st.progCopy.uTexA, 0);
            gl.pglUniform1f(st.progCopy.uMixB, 0.0f);
            DrawQuad(st);
        }

        if (gl.pglGetError) {
            GLenum err = gl.pglGetError();
            if (err != kGL_NO_ERROR) {
                st.failCode = 21;
                snprintf(st.lastErr, sizeof(st.lastErr), "GL error 0x%X during post-fx", err);
            } else {
                st.failCode = 0;
                st.lastErr[0] = '\0';
            }
        }
        return st.failCode == 0;
    }

    SRWLOCK m_lock{};
    std::unordered_map<uintptr_t, std::unique_ptr<ContextFxState>> m_contexts;
};

} // namespace vortex::payload
