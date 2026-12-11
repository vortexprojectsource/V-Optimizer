#pragma once

#include <string>

namespace vortex::payload {

enum class GlDialect {
    Desktop120 = 0,
    Desktop150Core = 1,
    Gles2_100 = 2,
    Gles3_300 = 3
};

inline const char* DialectName(GlDialect d) {
    switch (d) {
    case GlDialect::Desktop120: return "GLSL_120";
    case GlDialect::Desktop150Core: return "GLSL_150_CORE";
    case GlDialect::Gles2_100: return "GLSL_ES_100";
    case GlDialect::Gles3_300: return "GLSL_ES_300";
    }
    return "UNKNOWN";
}

inline std::string BuildVertexShader(GlDialect d) {
    switch (d) {
    case GlDialect::Desktop150Core:
        return
            "#version 150 core\n"
            "in vec2 aPos;\n"
            "in vec2 aUV;\n"
            "out vec2 vUV;\n"
            "void main() { vUV = aUV; gl_Position = vec4(aPos, 0.0, 1.0); }\n";
    case GlDialect::Gles3_300:
        return
            "#version 300 es\n"
            "precision highp float;\n"
            "in vec2 aPos;\n"
            "in vec2 aUV;\n"
            "out vec2 vUV;\n"
            "void main() { vUV = aUV; gl_Position = vec4(aPos, 0.0, 1.0); }\n";
    case GlDialect::Gles2_100:
        return
            "#version 100\n"
            "precision highp float;\n"
            "attribute vec2 aPos;\n"
            "attribute vec2 aUV;\n"
            "varying vec2 vUV;\n"
            "void main() { vUV = aUV; gl_Position = vec4(aPos, 0.0, 1.0); }\n";
    case GlDialect::Desktop120:
    default:
        return
            "#version 120\n"
            "attribute vec2 aPos;\n"
            "attribute vec2 aUV;\n"
            "varying vec2 vUV;\n"
            "void main() { vUV = aUV; gl_Position = vec4(aPos, 0.0, 1.0); }\n";
    }
}

inline std::string FragPreamble(GlDialect d) {
    switch (d) {
    case GlDialect::Desktop150Core:
        return
            "#version 150 core\n"
            "#define V_IN in\n"
            "#define FRAG_COLOR vtxFragColor\n"
            "#define TEX2D texture\n"
            "out vec4 vtxFragColor;\n";
    case GlDialect::Gles3_300:
        return
            "#version 300 es\n"
            "precision highp float;\n"
            "#define V_IN in\n"
            "#define FRAG_COLOR vtxFragColor\n"
            "#define TEX2D texture\n"
            "out vec4 vtxFragColor;\n";
    case GlDialect::Gles2_100:
        return
            "#version 100\n"
            "precision highp float;\n"
            "#define V_IN varying\n"
            "#define FRAG_COLOR gl_FragColor\n"
            "#define TEX2D texture2D\n";
    case GlDialect::Desktop120:
    default:
        return
            "#version 120\n"
            "#define V_IN varying\n"
            "#define FRAG_COLOR gl_FragColor\n"
            "#define TEX2D texture2D\n";
    }
}

inline std::string BuildCopyShader(GlDialect d) {
    return FragPreamble(d) + R"(
V_IN vec2 vUV;
uniform sampler2D uTexA;
uniform sampler2D uTexB;
uniform float uMixB;
void main() {
    vec3 a = TEX2D(uTexA, vUV).rgb;
    if (uMixB > 0.001) {
        vec3 b = TEX2D(uTexB, vUV).rgb;
        a = mix(a, b, uMixB);
    }
    FRAG_COLOR = vec4(a, 1.0);
}
)";
}

inline std::string BuildBrightPassShader(GlDialect d) {
    return FragPreamble(d) + R"(
V_IN vec2 vUV;
uniform sampler2D uCurTex;
uniform vec2 uTexel;
void main() {
    vec2 o = uTexel * 1.5;
    vec3 c = 0.40 * TEX2D(uCurTex, vUV).rgb;
    c += 0.15 * TEX2D(uCurTex, vUV + vec2( o.x,  o.y)).rgb;
    c += 0.15 * TEX2D(uCurTex, vUV + vec2(-o.x,  o.y)).rgb;
    c += 0.15 * TEX2D(uCurTex, vUV + vec2( o.x, -o.y)).rgb;
    c += 0.15 * TEX2D(uCurTex, vUV + vec2(-o.x, -o.y)).rgb;
    float l = max(max(c.r, c.g), c.b);
    float knee = smoothstep(0.50, 0.90, l);
    FRAG_COLOR = vec4(c * knee, 1.0);
}
)";
}

inline std::string BuildGaussianBlurShader(GlDialect d) {
    return FragPreamble(d) + R"(
V_IN vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uDir;
uniform float uIsFlow;
void main() {
    vec4 s0  = TEX2D(uTex, vUV);
    vec4 s1a = TEX2D(uTex, vUV + uDir * 1.384615);
    vec4 s1b = TEX2D(uTex, vUV - uDir * 1.384615);
    vec4 s2a = TEX2D(uTex, vUV + uDir * 3.230769);
    vec4 s2b = TEX2D(uTex, vUV - uDir * 3.230769);
    if (uIsFlow > 0.5) {
        // Energy-weighted flow dilation keeps moving objects at full velocity across edges
        // instead of letting zero-velocity empty background dilute them.
        float w0  = 0.227027 * (0.15 + s0.a);
        float w1a = 0.316216 * (0.15 + s1a.a);
        float w1b = 0.316216 * (0.15 + s1b.a);
        float w2a = 0.070270 * (0.15 + s2a.a);
        float w2b = 0.070270 * (0.15 + s2b.a);
        float wSum = w0 + w1a + w1b + w2a + w2b;
        vec2 avgVel = (s0.rg * w0 + s1a.rg * w1a + s1b.rg * w1b + s2a.rg * w2a + s2b.rg * w2b) / wSum;
        float blurConf = s0.b * 0.227027 + (s1a.b + s1b.b) * 0.316216 + (s2a.b + s2b.b) * 0.070270;
        float blurEner = s0.a * 0.227027 + (s1a.a + s1b.a) * 0.316216 + (s2a.a + s2b.a) * 0.070270;
        float maxConf = max(s0.b, max(max(s1a.b, s1b.b), max(s2a.b, s2b.b)) * 0.85);
        float maxEner = max(s0.a, max(max(s1a.a, s1b.a), max(s2a.a, s2b.a)) * 0.85);
        FRAG_COLOR = vec4(avgVel, mix(blurConf, maxConf, 0.45), mix(blurEner, maxEner, 0.45));
    } else {
        vec4 outv = s0 * 0.227027 + (s1a + s1b) * 0.316216 + (s2a + s2b) * 0.070270;
        FRAG_COLOR = vec4(outv.rgb, 1.0);
    }
}
)";
}

inline std::string BuildOpticalFlowShader(GlDialect d) {
    return FragPreamble(d) + R"(
V_IN vec2 vUV;
uniform sampler2D uCurTex;
uniform sampler2D uPrevTex;
uniform sampler2D uPrevFlowTex;
uniform vec2 uTexel;
uniform float uBlendPrev;

float lumaAt(sampler2D s, vec2 uv) {
    return dot(TEX2D(s, clamp(uv, vec2(0.002), vec2(0.998))).rgb, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec2 stepUv = uTexel * 3.0;
    float c0 = lumaAt(uCurTex, vUV);
    float p0 = lumaAt(uPrevTex, vUV);
    float diff0 = abs(c0 - p0);
    float localMax = max(diff0, max(
        max(abs(lumaAt(uCurTex, vUV + vec2(stepUv.x * 2.0, 0.0)) - lumaAt(uPrevTex, vUV + vec2(stepUv.x * 2.0, 0.0))),
            abs(lumaAt(uCurTex, vUV - vec2(stepUv.x * 2.0, 0.0)) - lumaAt(uPrevTex, vUV - vec2(stepUv.x * 2.0, 0.0)))),
        max(abs(lumaAt(uCurTex, vUV + vec2(0.0, stepUv.y * 2.0)) - lumaAt(uPrevTex, vUV + vec2(0.0, stepUv.y * 2.0))),
            abs(lumaAt(uCurTex, vUV - vec2(0.0, stepUv.y * 2.0)) - lumaAt(uPrevTex, vUV - vec2(0.0, stepUv.y * 2.0))))));

    float gDiff =
        abs(lumaAt(uCurTex, vec2(0.25, 0.25)) - lumaAt(uPrevTex, vec2(0.25, 0.25))) +
        abs(lumaAt(uCurTex, vec2(0.75, 0.25)) - lumaAt(uPrevTex, vec2(0.75, 0.25))) +
        abs(lumaAt(uCurTex, vec2(0.50, 0.50)) - lumaAt(uPrevTex, vec2(0.50, 0.50))) +
        abs(lumaAt(uCurTex, vec2(0.25, 0.75)) - lumaAt(uPrevTex, vec2(0.25, 0.75))) +
        abs(lumaAt(uCurTex, vec2(0.75, 0.75)) - lumaAt(uPrevTex, vec2(0.75, 0.75)));

    vec4 prevEncoded = TEX2D(uPrevFlowTex, vUV);
    vec2 prevFlow = (prevEncoded.rg - 0.5) * 0.11; // decode +-0.055
    float prevConf = prevEncoded.b;
    float prevEnergy = prevEncoded.a;

    // Only coast if BOTH this pixel's neighborhood AND the global anchors show an unchanged frame
    if (localMax < 0.008 && gDiff < 0.012) {
        vec2 holdFlow = prevFlow * 0.94;
        vec2 encHold = clamp(holdFlow / 0.11 + 0.5, 0.0, 1.0);
        FRAG_COLOR = vec4(encHold.x, encHold.y, clamp(prevConf * 0.94, 0.0, 1.0), clamp(prevEnergy * 0.94, 0.0, 1.0));
        return;
    }

    // 5-tap structure tensor Lucas-Kanade for smooth sub-texel camera & object pans
    float Axx = 0.0, Ayy = 0.0, Axy = 0.0, bxt = 0.0, byt = 0.0;
    vec2 offs[5];
    offs[0] = vec2(0.0, 0.0);
    offs[1] = vec2(stepUv.x, 0.0);
    offs[2] = vec2(-stepUv.x, 0.0);
    offs[3] = vec2(0.0, stepUv.y);
    offs[4] = vec2(0.0, -stepUv.y);
    for (int i = 0; i < 5; ++i) {
        vec2 p = vUV + offs[i];
        float ix = (lumaAt(uCurTex, p + vec2(stepUv.x, 0.0)) - lumaAt(uCurTex, p - vec2(stepUv.x, 0.0))) * 0.5;
        float iy = (lumaAt(uCurTex, p + vec2(0.0, stepUv.y)) - lumaAt(uCurTex, p - vec2(0.0, stepUv.y))) * 0.5;
        float it = lumaAt(uCurTex, p) - lumaAt(uPrevTex, p);
        Axx += ix * ix;
        Ayy += iy * iy;
        Axy += ix * iy;
        bxt -= ix * it;
        byt -= iy * it;
    }

    float reg = 0.0020;
    float d0 = Axx + reg;
    float d1 = Ayy + reg;
    float det = d0 * d1 - Axy * Axy + 1e-5;
    vec2 lkPx = vec2(d1 * bxt - Axy * byt, d0 * byt - Axy * bxt) / det;
    vec2 flow = clamp(lkPx * stepUv, vec2(-0.055), vec2(0.055));

    // 3-point local signature directional matching picks the strongest velocity without cancelling
    vec2 bestCand = vec2(0.0);
    float bestErr = diff0 + 0.5 * abs(lumaAt(uCurTex, vUV + stepUv) - lumaAt(uPrevTex, vUV + stepUv));
    vec2 dirs[8];
    dirs[0] = vec2( 1.0,  0.0);
    dirs[1] = vec2(-1.0,  0.0);
    dirs[2] = vec2( 0.0,  1.0);
    dirs[3] = vec2( 0.0, -1.0);
    dirs[4] = vec2( 0.707,  0.707);
    dirs[5] = vec2(-0.707,  0.707);
    dirs[6] = vec2( 0.707, -0.707);
    dirs[7] = vec2(-0.707, -0.707);
    if (diff0 > 0.012) {
        for (int k = 0; k < 8; ++k) {
            vec2 dv1 = dirs[k] * 0.014;
            float e1 = abs(c0 - lumaAt(uPrevTex, vUV - dv1)) +
                       0.5 * abs(lumaAt(uCurTex, vUV + stepUv) - lumaAt(uPrevTex, vUV + stepUv - dv1));
            if (e1 < bestErr * 0.80) {
                bestErr = e1;
                bestCand = dv1;
            }
            vec2 dv2 = dirs[k] * 0.028;
            float e2 = abs(c0 - lumaAt(uPrevTex, vUV - dv2)) +
                       0.5 * abs(lumaAt(uCurTex, vUV + stepUv) - lumaAt(uPrevTex, vUV + stepUv - dv2));
            if (e2 < bestErr * 0.80) {
                bestErr = e2;
                bestCand = dv2;
            }
        }
    }
    if (length(bestCand) > 0.001) {
        flow = mix(flow, bestCand * 1.15, 0.72);
    }

    float gradEnergy = Axx + Ayy;
    float motionEnergy = smoothstep(0.008, 0.110, diff0);
    float conf = max(smoothstep(0.0005, 0.018, gradEnergy), motionEnergy * 0.80) * motionEnergy;
    flow *= motionEnergy;

    float curAlpha = 1.0 - uBlendPrev;
    vec2 outFlow = mix(prevFlow * 0.90, flow, clamp(max(curAlpha, motionEnergy * 0.72), 0.18, 0.82));
    float outConf = mix(prevConf * 0.88, conf, clamp(max(curAlpha, motionEnergy * 0.72), 0.18, 0.82));
    float outEnergy = mix(prevEnergy * 0.88, motionEnergy, clamp(max(curAlpha, motionEnergy * 0.75), 0.18, 0.85));

    vec2 enc = clamp(outFlow / 0.11 + 0.5, 0.0, 1.0);
    FRAG_COLOR = vec4(enc.x, enc.y, clamp(outConf, 0.0, 1.0), clamp(outEnergy, 0.0, 1.0));
}
)";
}

inline std::string BuildCompositeShader(GlDialect d) {
    return FragPreamble(d) + R"(
V_IN vec2 vUV;
uniform sampler2D uCurTex;
uniform sampler2D uAccumTex;
uniform sampler2D uFlowTex;
uniform sampler2D uBloomTex;
uniform vec2 uTexel;
uniform float uSat;
uniform float uCon;
uniform float uShp;
uniform float uWarm;
uniform float uBloom;
uniform float uLift;
uniform float uMblur;
uniform float uVig;
uniform float uHdr;
uniform float uAmb;
uniform float uFpsScale;

void main() {
    vec3 cur = TEX2D(uCurTex, vUV).rgb;
    vec3 color = cur;
    float flowMag = 0.0;

    if (uMblur > 0.001) {
        vec4 f = TEX2D(uFlowTex, vUV);
        vec2 vel = (f.rg - 0.5) * 0.11; // +-0.055 UV max
        float conf = f.b;
        float energy = f.a;

        // Pure continuous directional optical-flow convolution (zero discrete ghost/onion-skin echoes!)
        vec2 blurVec = vel * uMblur * (0.65 + 0.75 * conf) * uFpsScale;
        float mag = length(blurVec);
        flowMag = clamp(mag * 32.0, 0.0, 1.0);
        if (mag > 0.036) {
            blurVec *= (0.036 / mag);
        }

        if (mag > 0.00025) {
            // Interleaved Gradient Noise jitter eliminates stepping/banding between samples
            float ign = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
            float jitter = (ign - 0.5) * (1.0 / 11.0);
            vec3 sum = vec3(0.0);
            float wSum = 0.0;
            for (int i = -10; i <= 10; ++i) {
                float t = (float(i) / 10.5) + jitter;
                float w = exp(-t * t * 1.25);
                vec2 suv = clamp(vUV + blurVec * t, vec2(0.001), vec2(0.999));
                sum += TEX2D(uCurTex, suv).rgb * w;
                wSum += w;
            }
            float act = smoothstep(0.00025, 0.0014, mag);
            color = mix(cur, sum / wSum, act);
        }
    }

    // Contrast-Adaptive Sharpening (CAS-style with halo guard)
    if (uShp > 0.001) {
        vec3 n = TEX2D(uCurTex, vUV + vec2(0.0,  uTexel.y)).rgb;
        vec3 s = TEX2D(uCurTex, vUV - vec2(0.0,  uTexel.y)).rgb;
        vec3 e = TEX2D(uCurTex, vUV + vec2( uTexel.x, 0.0)).rgb;
        vec3 w = TEX2D(uCurTex, vUV - vec2( uTexel.x, 0.0)).rgb;
        vec3 avg = 0.25 * (n + s + e + w);
        vec3 minC = min(color, min(min(n, s), min(e, w)));
        vec3 maxC = max(color, max(max(n, s), max(e, w)));
        vec3 detail = color - avg;
        float motionAtten = 1.0 - 0.60 * flowMag * uMblur;
        vec3 sharpened = color + detail * (uShp * 1.15 * motionAtten);
        vec3 lo = minC - 0.08 * uShp;
        vec3 hi = maxC + 0.08 * uShp;
        color = mix(sharpened, clamp(sharpened, lo, hi), 0.65);
    }

    // Color temperature warmth/tint
    if (abs(uWarm) > 0.001) {
        color *= vec3(1.0 + uWarm * 0.24, 1.0 + uWarm * 0.04, 1.0 - uWarm * 0.26);
    }

    // Contrast (clamp negative toe so shadows aren't driven below 0 before Shadow Lift)
    if (abs(uCon - 1.0) > 0.001) {
        color = max((color - 0.5) * uCon + 0.5, vec3(0.0));
    }

    // Saturation
    if (abs(uSat - 1.0) > 0.001) {
        float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
        color = mix(vec3(luma), color, uSat);
    }

    // HDR Pop (midtone/highlight S-curve, shadow-safe so lifted shadows stay visible)
    if (uHdr > 0.001) {
        vec3 x = clamp(color, 0.0, 1.0);
        float lumH = dot(x, vec3(0.2126, 0.7152, 0.0722));
        vec3 scurve = x * x * (3.0 - 2.0 * x);
        float hdrMask = smoothstep(0.08, 0.55, lumH);
        color = mix(color, scurve, uHdr * 0.55 * hdrMask) + uHdr * 0.07 * x * (1.0 - x);
    }

    // Shadow lift (applied after contrast/HDR curve so dark shadows are cleanly lifted)
    if (uLift > 0.001) {
        float lum = dot(clamp(color, 0.0, 1.0), vec3(0.2126, 0.7152, 0.0722));
        float shadowMask = pow(1.0 - clamp(lum * 1.35, 0.0, 1.0), 1.5);
        color += vec3(uLift * 0.72 * shadowMask);
    }

    // Bloom & Ambient Light share the smoothed highlight buffer
    if (uBloom > 0.001 || uAmb > 0.001) {
        vec3 blm = TEX2D(uBloomTex, vUV).rgb;
        if (uBloom > 0.001) {
            color += blm * (uBloom * 1.35);
        }
        if (uAmb > 0.001) {
            color += blm * (uAmb * 0.28) + vec3(uAmb * 0.045);
        }
    }

    // Vignette
    if (uVig > 0.001) {
        vec2 dv = (vUV - 0.5) * vec2(1.0, 0.88);
        float vigFactor = 1.0 - uVig * 0.62 * smoothstep(0.32, 0.92, dot(dv, dv) * 1.9);
        color *= vigFactor;
    }

    FRAG_COLOR = vec4(clamp(color, 0.0, 1.0), 1.0);
}
)";
}

} // namespace vortex::payload
