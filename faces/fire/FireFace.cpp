/*****************************************************************************
* | File      	:   FireFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Procedural fireplace flames, leaning with tilt.
******************************************************************************/
#include "FireFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kStepS     = 0.045f; // швидкість полум'я (с на крок; менше = швидше)
    constexpr float kCooling   = 0.19f;  // як швидко язики гаснуть угорі (більше = нижчий вогонь)
    constexpr float kWindGain  = 2.2f;   // наскільки сильно нахил «здуває» полум'я
    constexpr float kWindSign  = 1.0f;   // -1.0f — якщо полум'я хилиться не в той бік

    // Палітра: чорний -> темно-червоний -> помаранчевий -> яскраво-жовтий.
    constexpr GradientStop kPalette[] = {
        {0.00f, Color{0.0f, 0.0f, 0.0f}},
        {0.18f, Color{3.4f, 0.0f, 0.0f}},
        {0.38f, Color{8.5f, 0.3f, 0.0f}},
        {0.58f, Color{10.0f, 3.4f, 0.0f}},
        {0.80f, Color{10.0f, 7.2f, 0.0f}},
        {1.00f, Color{10.0f, 9.5f, 3.0f}},
    };
}

FireFace::FireFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0xF12Eu) {}

void FireFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

void FireFace::step() {
    // Embers along the hidden bottom row, flickering independently.
    for (int x = 0; x < FACE_WIDTH; x++) {
        heat_[kRows - 1][x] = rng_.chance(0.2f) ? rng_.range(0.45f, 0.7f) : rng_.range(0.8f, 1.0f);
    }
    // Classic fire spread: every cell copies the cell below it, taken from
    // one column left or right at random (biased by the wind, which is what
    // makes the flames lean), and loses a random amount of heat. Columns
    // that happen to lose little shoot up as tongues of flame.
    float pLeft = 0.25f * (1.0f + wind_);   // heat from the left -> leans right
    float pRight = 0.25f * (1.0f - wind_);
    for (int y = 0; y < kRows - 1; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            float r = rng_.uniform();
            int sx = r < pLeft ? x - 1 : (r < pLeft + pRight ? x + 1 : x);
            if (sx < 0) sx = 0;
            if (sx >= FACE_WIDTH) sx = FACE_WIDTH - 1;
            float loss = rng_.chance(0.45f) ? 0.0f : rng_.range(0.6f, 2.6f) * kCooling;
            float h = heat_[y + 1][sx] - loss;
            heat_[y][x] = h < 0.0f ? 0.0f : h;
        }
    }
}

FaceFrame FireFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;

    // Sideways tilt, relative to the upright picture, becomes wind.
    float lgx, lgy;
    orient_.localGravity(lgx, lgy);
    float targetWind = clampf(lgx * kWindGain * kWindSign, -1.0f, 1.0f);
    wind_ += (targetWind - wind_) * clamp01(dt * 4.0f);

    stepTimerS_ += dt;
    if (stepTimerS_ >= kStepS) {
        stepTimerS_ = 0.0f;
        step();
    }

    FaceFrame frame{};
    // The simulation runs ~20 steps/s; easing the displayed heat towards it
    // keeps that from looking choppy at 400 frames/s.
    float ease = clamp01(dt / 0.05f);
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            shown_[y][x] += (heat_[y][x] - shown_[y][x]) * ease;
            orient_.put(frame, x, y, gradient(kPalette, shown_[y][x]));
        }
    }
    clampFrame(frame);
    return frame;
}
