/*****************************************************************************
* | File      	:   KaleidoscopeFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Kaleidoscope: moving colored points mirrored into four
*                   quadrants.
******************************************************************************/
#include "KaleidoscopeFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kSpeed      = 1.0f;  // швидкість руху точок
    constexpr float kTrailS     = 0.45f; // довжина слідів (с)
    constexpr bool  kEightFold  = false; // true — ще й дзеркало по діагоналі (8 променів)
    constexpr float kSaturation = 0.9f;  // насиченість кольорів (0..1)
}

KaleidoscopeFace::KaleidoscopeFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0x4A1Eu) {
    scramble();
}

void KaleidoscopeFace::scramble() {
    // Irrational-ish frequency ratios, so the pattern never quite repeats.
    for (int i = 0; i < kPoints; i++) {
        Point &p = points_[i];
        p.fx = rng_.range(0.23f, 0.71f);
        p.fy = rng_.range(0.19f, 0.67f);
        p.px = rng_.range(0.0f, 6.28f);
        p.py = rng_.range(0.0f, 6.28f);
        p.hue = rng_.uniform();
        p.hueSpeed = rng_.range(0.015f, 0.05f) * (rng_.chance(0.5f) ? 1.0f : -1.0f);
    }
}

void KaleidoscopeFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    rng_.mix(imuEntropy(sample));
}

FaceFrame KaleidoscopeFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    t_ += dt * kSpeed;
    motion_.update(sample_, dt);
    twistCooldownS_ -= dt;
    if (motion_.shaking() && motion_.shookLongEnough() && twistCooldownS_ <= 0.0f) {
        scramble();
        twistCooldownS_ = 1.0f;
    }

    // Trails fade.
    float fade = expf(-dt / kTrailS);
    for (int y = 0; y < kQ; y++)
        for (int x = 0; x < kQ; x++) trail_[y][x] = scale(trail_[y][x], fade);

    // Each point paints a soft dot into the 4x4 sector. Frequencies drift
    // slowly too, so the paths keep changing shape.
    for (int i = 0; i < kPoints; i++) {
        Point &p = points_[i];
        p.hue += p.hueSpeed * dt;
        float wobble = 0.15f * sinf(t_ * 0.05f + i);
        float x = 1.5f + 1.9f * sinf(t_ * (p.fx + wobble) * 2.0f + p.px);
        float y = 1.5f + 1.9f * sinf(t_ * (p.fy - wobble) * 2.0f + p.py);
        Color c = hsv(p.hue, kSaturation, 1.0f);
        for (int qy = 0; qy < kQ; qy++) {
            for (int qx = 0; qx < kQ; qx++) {
                float dx = qx - x, dy = qy - y;
                float w = expf(-(dx * dx + dy * dy) / 0.45f);
                if (w < 0.05f) continue;
                trail_[qy][qx] = maxc(trail_[qy][qx], scale(c, w));
            }
        }
    }

    FaceFrame frame{};
    for (int qy = 0; qy < kQ; qy++) {
        for (int qx = 0; qx < kQ; qx++) {
            Color c = trail_[qy][qx];
            if (kEightFold) c = maxc(c, trail_[qx][qy]);
            // The sector's (3, 3) corner touches the centre of the screen.
            putScreen(frame, qx, qy, c);
            putScreen(frame, 7 - qx, qy, c);
            putScreen(frame, qx, 7 - qy, c);
            putScreen(frame, 7 - qx, 7 - qy, c);
        }
    }
    clampFrame(frame);
    return frame;
}
