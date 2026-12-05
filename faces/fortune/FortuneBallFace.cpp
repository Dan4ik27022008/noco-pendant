/*****************************************************************************
* | File      	:   FortuneBallFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Fortune ball: shake it, and a yes / no / try-again sign
*                   appears out of the fog.
******************************************************************************/
#include "FortuneBallFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // SETTINGS
    // =========================================================================
    constexpr float kSettleS  = 0.6f;  // how long to hold still after shaking before the answer (s)
    constexpr float kRevealS  = 1.6f;  // how long the answer takes to emerge from the fog (s)
    constexpr float kShowS    = 6.0f;  // how long the answer stays on screen (s)
    constexpr float kFadeOutS = 1.5f;  // how long it takes to dissolve back into the fog (s)

    // Answer probabilities (relative weights): Yes / No / Try again.
    constexpr int kWeightYes = 4;
    constexpr int kWeightNo = 4;
    constexpr int kWeightAgain = 2;

    constexpr Color kFogDark{1.6f, 0.0f, 3.6f};   // deep violet-blue fog
    constexpr Color kFogLight{3.6f, 0.6f, 9.0f};  // lighter swirls of fog

    constexpr Color kYesColor{0.0f, 9.0f, 0.0f};
    constexpr Color kNoColor{10.0f, 0.0f, 0.0f};
    constexpr Color kAgainColor{10.0f, 7.2f, 0.0f};

    constexpr const char *kTick[FACE_HEIGHT] = {
        "........",
        ".......#",
        "......##",
        "#....##.",
        "##..##..",
        ".####...",
        "..##....",
        "........",
    };
    constexpr const char *kCross[FACE_HEIGHT] = {
        "#......#",
        "##....##",
        ".##..##.",
        "..####..",
        "..####..",
        ".##..##.",
        "##....##",
        "#......#",
    };
    constexpr const char *kQuestion[FACE_HEIGHT] = {
        "..####..",
        ".##..##.",
        ".....##.",
        "....##..",
        "...##...",
        "...##...",
        "........",
        "...##...",
    };
}

FortuneBallFace::FortuneBallFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0x8BA11u) {}

void FortuneBallFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

FaceFrame FortuneBallFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    motion_.update(sample_, dt);
    stateS_ += dt;

    // Any real shake (re)starts the question, whatever is on screen.
    if (motion_.shaking() && motion_.shookLongEnough() && state_ != State::Shaking) {
        state_ = State::Shaking;
        stateS_ = 0.0f;
    }

    switch (state_) {
        case State::Fog:
            break;
        case State::Shaking:
            if (motion_.sinceShakeS() >= kSettleS) {
                int total = kWeightYes + kWeightNo + kWeightAgain;
                int pick = rng_.below(total);
                answer_ = pick < kWeightYes ? 0 : (pick < kWeightYes + kWeightNo ? 1 : 2);
                state_ = State::Reveal;
                stateS_ = 0.0f;
            }
            break;
        case State::Reveal:
            if (stateS_ >= kRevealS) { state_ = State::Show; stateS_ = 0.0f; }
            break;
        case State::Show:
            if (stateS_ >= kShowS) { state_ = State::FadeOut; stateS_ = 0.0f; }
            break;
        case State::FadeOut:
            if (stateS_ >= kFadeOutS) { state_ = State::Fog; stateS_ = 0.0f; }
            break;
    }

    // How visible the answer is (0..1); the fog thins out as it appears.
    float sign = 0.0f;
    if (state_ == State::Reveal) sign = smoothstep(0.0f, 1.0f, stateS_ / kRevealS);
    else if (state_ == State::Show) sign = 1.0f;
    else if (state_ == State::FadeOut) sign = 1.0f - smoothstep(0.0f, 1.0f, stateS_ / kFadeOutS);

    // The fog churns while shaken and calms down afterwards.
    float targetEnergy = (state_ == State::Shaking && motion_.shaking()) ? 1.0f : 0.0f;
    fogEnergy_ += (targetEnergy - fogEnergy_) * clamp01(dt * 2.0f);
    fogPhase_ += dt * (0.45f + 3.0f * fogEnergy_);

    FaceFrame frame{};
    float t = fogPhase_;
    float fogAmount = (1.0f - 0.8f * sign) * (0.75f + 0.45f * fogEnergy_);
    for (int ly = 0; ly < FACE_HEIGHT; ly++) {
        for (int lx = 0; lx < FACE_WIDTH; lx++) {
            float swirl = sinf(lx * 0.8f + 1.4f * sinf(ly * 0.6f + t * 0.7f) + t)
                        * cosf(ly * 0.7f - t * 0.6f + 0.9f * sinf(lx * 0.5f - t * 0.5f));
            float v = 0.5f + 0.5f * swirl;
            Color fog = scale(lerp(kFogDark, kFogLight, v * v), fogAmount);
            orient_.put(frame, lx, ly, fog);
        }
    }

    if (sign > 0.0f) {
        const char *const *art = answer_ == 0 ? kTick : (answer_ == 1 ? kCross : kQuestion);
        Color c = answer_ == 0 ? kYesColor : (answer_ == 1 ? kNoColor : kAgainColor);
        for (int ly = 0; ly < FACE_HEIGHT; ly++) {
            for (int lx = 0; lx < FACE_WIDTH; lx++) {
                if (art[ly][lx] != '#') continue;
                int sx, sy;
                orient_.toScreen(lx, ly, sx, sy);
                Color under = frame.pixels[sy][sx];
                putScreen(frame, sx, sy, lerp(under, c, sign));
            }
        }
    }
    clampFrame(frame);
    return frame;
}
