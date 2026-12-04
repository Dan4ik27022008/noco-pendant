/*****************************************************************************
* | File      	:   AquariumFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Mini aquarium: a goldfish swimming to and fro, rising
*                   bubbles.
******************************************************************************/
#include "AquariumFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kFishSpeed   = 1.3f;  // швидкість рибки (пікселів/с)
    constexpr float kBubbleEvery = 1.0f;  // в середньому раз на N секунд з'являється бульбашка
    constexpr float kBubbleSpeed = 2.0f;  // швидкість підйому бульбашок (пікселів/с)
    constexpr bool  kSeaweed     = true;  // водорості на дні

    constexpr Color kFishBody{10.0f, 3.4f, 0.0f};  // помаранчева рибка
    constexpr Color kFishTail{10.0f, 1.2f, 0.0f};  // хвіст трохи червоніший
    constexpr Color kFishEye{8.5f, 8.5f, 8.5f};
    constexpr Color kBubble{0.0f, 7.2f, 10.0f};    // бірюзові бульбашки
    constexpr Color kWeed{0.0f, 6.0f, 1.0f};

    // The fish, facing right, two tail-wag frames. 'O' body, 'T' tail,
    // 'E' eye.
    constexpr int kFishW = 5, kFishH = 3;
    constexpr const char *kFishFrames[2][kFishH] = {
        {"T.OO.", "TOOEO", "T.OO."},   // tail fanned out
        {"..OO.", "TTOEO", "..OO."},   // tail swept straight
    };

    // Seaweed: column, height.
    constexpr int kWeedX[2] = {1, 6};
    constexpr int kWeedH[2] = {3, 2};
}

AquariumFace::AquariumFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0xF15Eu) {
    fishX_ = rng_.range(0.0f, 3.0f);
    fishY_ = fishTargetY_ = rng_.range(1.0f, 3.0f);
    fishDir_ = rng_.chance(0.5f) ? 1 : -1;
}

void AquariumFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

void AquariumFace::updateFish(float dt) {
    tailS_ += dt;
    if (pauseS_ > 0.0f) {
        pauseS_ -= dt;
        if (pauseS_ <= 0.0f) fishDir_ = -fishDir_;
        return;
    }
    fishX_ += fishDir_ * kFishSpeed * dt;
    const float maxX = FACE_WIDTH - kFishW;
    if (fishX_ <= 0.0f || fishX_ >= maxX) {
        fishX_ = clampf(fishX_, 0.0f, maxX);
        pauseS_ = rng_.range(0.3f, 1.2f);   // a little rest at the glass
    } else if (rng_.chance(0.08f * dt)) {
        pauseS_ = rng_.range(0.4f, 0.9f);   // and sometimes changes its mind
    }
    // Drifts gently up and down towards a new depth now and then.
    if (rng_.chance(0.3f * dt)) fishTargetY_ = rng_.range(0.0f, 4.0f);
    fishY_ += (fishTargetY_ - fishY_) * clamp01(dt * 0.8f);
}

void AquariumFace::updateBubbles(float dt) {
    bubbleTimerS_ -= dt;
    if (bubbleTimerS_ <= 0.0f) {
        bubbleTimerS_ = rng_.range(0.4f, 1.6f) * kBubbleEvery;
        int burst = rng_.chance(0.25f) ? 2 : 1;
        float x = rng_.range(2.0f, 5.0f);
        for (Bubble &b : bubbles_) {
            if (b.alive || burst == 0) continue;
            b = Bubble{x, 7.5f + (2 - burst) * 0.8f, kBubbleSpeed * rng_.range(0.8f, 1.2f), rng_.range(0.0f, 6.28f), true};
            burst--;
        }
    }
    for (Bubble &b : bubbles_) {
        if (!b.alive) continue;
        b.y -= b.speed * dt;
        b.phase += dt * 4.0f;
        if (b.y < -0.5f) b.alive = false;
    }
}

FaceFrame AquariumFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    t_ += dt;
    updateFish(dt);
    updateBubbles(dt);

    FaceFrame frame{};

    if (kSeaweed) {
        for (int i = 0; i < 2; i++) {
            for (int h = 0; h < kWeedH[i]; h++) {
                // Sways more towards the tip.
                float sway = 0.55f * h * sinf(t_ * 1.3f + i * 2.0f);
                int x = kWeedX[i] + static_cast<int>(lroundf(sway));
                orient_.put(frame, x, FACE_HEIGHT - 1 - h, kWeed);
            }
        }
    }

    for (const Bubble &b : bubbles_) {
        if (!b.alive) continue;
        int x = static_cast<int>(lroundf(b.x + 0.45f * sinf(b.phase)));
        int y = static_cast<int>(lroundf(b.y));
        orient_.put(frame, x, y, kBubble);
    }

    const char *const *fish = kFishFrames[static_cast<int>(tailS_ / 0.22f) & 1];
    int fx0 = static_cast<int>(lroundf(fishX_));
    int fy0 = static_cast<int>(lroundf(fishY_));
    for (int r = 0; r < kFishH; r++) {
        for (int c = 0; c < kFishW; c++) {
            // Mirror the sprite when swimming left.
            char p = fish[r][fishDir_ > 0 ? c : kFishW - 1 - c];
            Color col = p == 'O' ? kFishBody : (p == 'T' ? kFishTail : (p == 'E' ? kFishEye : Color{0, 0, 0}));
            if (!isBlack(col)) orient_.put(frame, fx0 + c, fy0 + r, col);
        }
    }
    clampFrame(frame);
    return frame;
}
