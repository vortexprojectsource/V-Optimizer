#pragma once
#include <windows.h>
#include <cmath>
#include <algorithm>

class AnimFloat {
public:
    float current = 0.0f;
    float target = 0.0f;
    float speed = 16.0f; // Snappy smooth rate

    AnimFloat(float initial = 0.0f, float spd = 16.0f) 
        : current(initial), target(initial), speed(spd) {}

    void Set(float val) {
        current = val;
        target = val;
    }

    void AnimateTo(float t) {
        target = t;
    }

    bool Update(float dt) {
        float diff = target - current;
        if (std::abs(diff) < 0.0008f) {
            current = target;
            return false; // Settled
        }
        // Frame-rate independent exponential damping for buttery smooth animation
        float factor = 1.0f - expf(-speed * dt);
        if (factor > 1.0f) factor = 1.0f;
        current += diff * factor;
        return true; // Still animating
    }

    bool IsActive() const {
        return std::abs(target - current) >= 0.0008f;
    }
};

class AnimationEngine {
private:
    LARGE_INTEGER freq;
    LARGE_INTEGER lastTime;

public:
    AnimationEngine() {
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&lastTime);
    }

    float GetDeltaTime() {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        float dt = static_cast<float>(now.QuadPart - lastTime.QuadPart) / static_cast<float>(freq.QuadPart);
        lastTime = now;
        // Cap dt to prevent massive jumps when returning from background
        if (dt > 0.05f) dt = 0.016f;
        if (dt < 0.0005f) dt = 0.001f;
        return dt;
    }

    void ResetTimer() {
        QueryPerformanceCounter(&lastTime);
    }
};
