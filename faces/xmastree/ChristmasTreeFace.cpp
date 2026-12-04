/*****************************************************************************
* | File      	:   ChristmasTreeFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Christmas tree with a star and twinkling garland lights.
******************************************************************************/
#include "ChristmasTreeFace.h"

#include "pico/time.h"

#include <array>

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kTwinkleS = 0.6f;   // як швидко гірлянда загоряється/гасне (с)
    constexpr bool  kSnow     = true;   // сніжинки пролітають повз ялинку

    constexpr Color kTree{0.0f, 6.0f, 1.0f};
    constexpr Color kTrunk{6.5f, 2.4f, 0.0f};
    constexpr Color kStar{10.0f, 7.2f, 0.0f};
    constexpr Color kSnowColor{7.0f, 7.0f, 8.5f};

    // Кольори вогників гірлянди.
    constexpr std::array kLightColors = {
        Color{10.0f, 0.0f, 0.0f},   // червоний
        Color{10.0f, 7.2f, 0.0f},   // золотий
        Color{0.0f, 3.6f, 10.0f},   // синій
        Color{10.5f, 3.4f, 4.8f},   // рожевий
        Color{8.5f, 8.5f, 8.5f},    // білий
        Color{7.2f, 0.0f, 10.0f},   // фіолетовий
    };

    // 'S' star, 'G' needles, 'L' needles with a garland light, 'T' trunk.
    constexpr const char *kArt[FACE_HEIGHT] = {
        "...SS...",
        "...GG...",
        "..GLGG..",
        ".GGGGLG.",
        "..LGGG..",
        ".GGLGGL.",
        "GLGGGLGG",
        "...TT...",
    };
}

ChristmasTreeFace::ChristmasTreeFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0x7EEEu) {
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            if (kArt[y][x] == 'L' && lightCount_ < kMaxLights) {
                lights_[lightCount_++] = Light{x, y, rng_.below(static_cast<int>(kLightColors.size())),
                                               0.0f, 1.0f, rng_.range(0.0f, 1.5f)};
            }
        }
    }
}

void ChristmasTreeFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

FaceFrame ChristmasTreeFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    t_ += dt;

    // Each light on its own random rhythm; it changes colour while dark.
    for (int i = 0; i < lightCount_; i++) {
        Light &l = lights_[i];
        l.timerS -= dt;
        if (l.timerS <= 0.0f) {
            l.target = l.target > 0.5f ? 0.0f : 1.0f;
            l.timerS = l.target > 0.5f ? rng_.range(0.8f, 2.5f) : rng_.range(0.3f, 1.0f);
            if (l.target > 0.5f) l.color = rng_.below(static_cast<int>(kLightColors.size()));
        }
        float k = clamp01(dt / kTwinkleS * 3.0f);
        l.level += (l.target - l.level) * k;
    }

    if (kSnow) {
        snowTimerS_ -= dt;
        if (snowTimerS_ <= 0.0f) {
            snowTimerS_ = rng_.range(0.8f, 2.2f);
            for (Snow &s : snow_) {
                if (s.alive) continue;
                s = Snow{static_cast<float>(rng_.below(FACE_WIDTH)), -0.5f, true};
                break;
            }
        }
        for (Snow &s : snow_) {
            if (!s.alive) continue;
            s.y += 1.2f * dt;
            if (s.y > 7.5f) s.alive = false;
        }
    }

    FaceFrame frame{};
    for (const Snow &s : snow_) {
        if (s.alive) orient_.put(frame, static_cast<int>(s.x), static_cast<int>(lroundf(s.y)), kSnowColor);
    }
    float starGlow = 0.8f + 0.2f * sinf(t_ * 2.3f) + (fmodf(t_, 5.0f) < 0.15f ? 0.3f : 0.0f);
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            switch (kArt[y][x]) {
                case 'S': orient_.put(frame, x, y, scale(kStar, starGlow)); break;
                case 'G':
                case 'L': orient_.put(frame, x, y, kTree); break;
                case 'T': orient_.put(frame, x, y, kTrunk); break;
                default: break;
            }
        }
    }
    for (int i = 0; i < lightCount_; i++) {
        const Light &l = lights_[i];
        orient_.put(frame, l.x, l.y, lerp(kTree, kLightColors[l.color], l.level));
    }
    clampFrame(frame);
    return frame;
}
