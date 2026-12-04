/*****************************************************************************
* | File      	:   YinYangFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Slowly rotating yin-yang.
******************************************************************************/
#include "YinYangFace.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kTurnSeconds = 24.0f; // за скільки секунд робить повний оберт (0 — не обертати)
    constexpr bool  kClockwise   = true;

    // «Чорна» половина не може бути чорною (вимкнений світлодіод зливається з
    // фоном), тому вона глибоко-синя.
    constexpr Color kLight{8.5f, 8.5f, 7.5f};
    constexpr Color kDark{0.0f, 1.6f, 6.5f};

    constexpr int kSS = 4;          // 4x4 subsamples per pixel
    constexpr float kR = 3.95f;     // radius in pixels
    constexpr float kDotR = 0.25f;  // eye radius, as a fraction of kR
}

void YinYangFace::feedImu(const ImuSample & /*sample*/) {
    // Purely time-driven.
}

FaceFrame YinYangFace::getFrame(uint32_t dtUs) {
    if (kTurnSeconds > 0.0f) {
        angle_ += (kClockwise ? 1.0f : -1.0f) * 6.2831853f * (dtUs / 1000000.0f) / kTurnSeconds;
        if (angle_ > 6.2831853f) angle_ -= 6.2831853f;
        if (angle_ < 0.0f) angle_ += 6.2831853f;
    }
    float ca = cosf(angle_), sa = sinf(angle_);
    const float half = kR * 0.5f, dot2 = (kR * kDotR) * (kR * kDotR), half2 = half * half, r2 = kR * kR;

    FaceFrame frame{};
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            int light = 0, dark = 0;
            for (int sy = 0; sy < kSS; sy++) {
                for (int sx = 0; sx < kSS; sx++) {
                    float px = x + (sx + 0.5f) / kSS - 4.0f;
                    float py = y + (sy + 0.5f) / kSS - 4.0f;
                    if (px * px + py * py > r2) continue;
                    // Rotate the sample point into the symbol's own frame.
                    float u = ca * px + sa * py;
                    float v = -sa * px + ca * py;
                    float dTop = u * u + (v + half) * (v + half);
                    float dBot = u * u + (v - half) * (v - half);
                    bool isLight;
                    if (dTop < dot2) isLight = false;       // dark eye in the light head
                    else if (dBot < dot2) isLight = true;   // light eye in the dark head
                    else if (dTop < half2) isLight = true;  // light head
                    else if (dBot < half2) isLight = false; // dark head
                    else isLight = u < 0.0f;                // the two halves
                    if (isLight) light++; else dark++;
                }
            }
            const float n = kSS * kSS;
            Color c = add(scale(kLight, light / n), scale(kDark, dark / n));
            putScreen(frame, x, y, c);
        }
    }
    clampFrame(frame);
    return frame;
}
