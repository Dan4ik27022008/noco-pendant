/*****************************************************************************
* | File      	:   DiceFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Six-sided die rolled by shaking, landing when the pendant
*                   is still.
******************************************************************************/
#include "DiceFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kRollFlipS   = 0.07f; // як часто міняється грань під час тряски (с)
    constexpr float kStillToLandS = 0.5f; // скільки лежати нерухомо, щоб кубик «впав» (с)
    constexpr float kMaxSettleS  = 2.5f;  // якщо після тряски не кладуть — впасти самому (с)
    constexpr bool  kRedOne      = true;  // одиниця червоною крапкою, як на класичних кубиках

    constexpr Color kPip{8.5f, 8.5f, 8.5f};      // білі крапки
    constexpr Color kPipOne{10.0f, 0.0f, 0.0f};  // червона «одиниця»

    // Pips are 2x2 blocks on a 3x3 grid (cells 0-1, 3-4, 6-7 each way).
    constexpr int kPos[3] = {0, 3, 6};
    // For each value, which of the 3x3 pip slots are lit ("row-major").
    constexpr const char *kLayouts[6] = {
        "....#....",  // 1
        "#.......#",  // 2
        "#...#...#",  // 3
        "#.#...#.#",  // 4
        "#.#.#.#.#",  // 5
        "#.##.##.#",  // 6
    };
}

DiceFace::DiceFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0xD1CEu) {
    value_ = 1 + rng_.below(6);
}

void DiceFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

void DiceFace::flip() {
    int v;
    do { v = 1 + rng_.below(6); } while (v == value_);
    value_ = v;
}

FaceFrame DiceFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    motion_.update(sample_, dt);
    landFlashS_ -= dt;

    if (motion_.shaking() && motion_.shookLongEnough()) {
        state_ = State::Rolling;
        flipIntervalS_ = kRollFlipS;
    }

    if (state_ == State::Rolling && !motion_.shaking()) {
        state_ = State::Settling;
    }

    if (state_ != State::Resting) {
        flipTimerS_ += dt;
        if (flipTimerS_ >= flipIntervalS_) {
            flipTimerS_ = 0.0f;
            flip();
            // Tumbling slows down once the shaking stops.
            if (state_ == State::Settling) flipIntervalS_ = fminf(flipIntervalS_ * 1.3f, 0.35f);
        }
        bool laidDown = motion_.stillS() >= kStillToLandS && flipIntervalS_ > 0.2f;
        if (state_ == State::Settling && (laidDown || motion_.sinceShakeS() >= kMaxSettleS)) {
            flip(); // the actual roll
            state_ = State::Resting;
            landFlashS_ = 0.4f;
        }
    }

    // Slightly dimmer while tumbling, a short bright flash on landing.
    float k = state_ == State::Resting ? 1.0f : 0.7f;
    if (landFlashS_ > 0.0f) k = 1.0f + 0.25f * landFlashS_ / 0.4f;

    FaceFrame frame{};
    const char *layout = kLayouts[value_ - 1];
    for (int slot = 0; slot < 9; slot++) {
        if (layout[slot] != '#') continue;
        int px = kPos[slot % 3], py = kPos[slot / 3];
        Color c = (kRedOne && value_ == 1) ? kPipOne : kPip;
        for (int dy = 0; dy < 2; dy++)
            for (int dx = 0; dx < 2; dx++) orient_.put(frame, px + dx, py + dy, scale(c, k));
    }
    clampFrame(frame);
    return frame;
}
