#pragma once

#include <algorithm>

class PageSlide {
public:
    static constexpr double duration = 0.42;

    static float ease(float progress) {
        float t = std::clamp(progress, 0.0f, 1.0f);
        float remaining = 1.0f - t;

        return 1.0f - remaining * remaining * remaining;
    }

    void setOpen(bool open, double now) {
        if (open == targetOpen) {
            return;
        }

        startVisibility = visibility(now);

        targetOpen = open;
        transitionStarted = now;
    }

    float visibility(double now) const {
        float elapsed = static_cast<float>((now - transitionStarted) / duration);

        float progress = ease(elapsed);

        float target = targetOpen ? 1.0f : 0.0f;

        return startVisibility + (target - startVisibility) * progress;
    }

private:
    bool targetOpen = false;

    double transitionStarted = -1000.0;

    float startVisibility = 0.0f;
};
