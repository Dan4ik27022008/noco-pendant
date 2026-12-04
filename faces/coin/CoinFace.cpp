/*****************************************************************************
* | File      	:   CoinFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Coin flip: spins while shaken, lands heads or tails when
*                   still.
******************************************************************************/
#include "CoinFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kSpinRadPerS  = 16.0f; // швидкість обертання під час тряски
    constexpr float kLandS        = 1.1f;  // як довго монета сповільнюється до приземлення (с)
    constexpr float kStillToLandS = 0.4f;  // скільки лежати нерухомо, щоб монета впала (с)
    constexpr float kMaxSpinS     = 2.5f;  // якщо після тряски не кладуть — впасти самій (с)
    constexpr float kGlintEveryS  = 4.0f;  // відблиск по монеті у спокої, раз на N секунд

    constexpr Color kGold{10.0f, 5.6f, 0.0f};        // «герб» — золота сторона
    constexpr Color kGoldBright{10.0f, 9.5f, 3.4f};  // емблема-сонце
    constexpr Color kSilver{6.0f, 6.5f, 7.5f};       // «цифра» — срібна сторона
    constexpr Color kRim{7.0f, 4.0f, 1.0f};          // ребро, коли монета боком

    // Emblems drawn on top of each face: 'B' brighter, 'D' dark (off).
    constexpr const char *kHeads[FACE_HEIGHT] = {
        "........",
        "........",
        "...BB...",
        "..BBBB..",
        "..BBBB..",
        "...BB...",
        "........",
        "........",
    };
    constexpr const char *kTails[FACE_HEIGHT] = {
        "........",
        "....D...",
        "...DD...",
        "....D...",
        "....D...",
        "....D...",
        "...DDD..",
        "........",
    };
    constexpr float kR = 3.7f;
    constexpr float kTwoPi = 6.2831853f;
}

CoinFace::CoinFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0xC014u) {
    angle_ = rng_.chance(0.5f) ? 0.0f : 3.1415927f;
}

void CoinFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

FaceFrame CoinFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    motion_.update(sample_, dt);

    if (motion_.shaking() && motion_.shookLongEnough()) {
        state_ = State::Spinning;
    }
    switch (state_) {
        case State::Resting:
            glintS_ += dt;
            if (glintS_ > kGlintEveryS) glintS_ = 0.0f;
            break;
        case State::Spinning:
            angle_ += kSpinRadPerS * dt;
            if (!motion_.shaking() && (motion_.stillS() >= kStillToLandS || motion_.sinceShakeS() >= kMaxSpinS)) {
                // Pick the side now, then ease the spin out onto it: a whole
                // number of half turns ahead, at least two turns away.
                bool heads = rng_.chance(0.5f);
                float halfTurns = ceilf((angle_ + 2.0f * kTwoPi) / 3.1415927f);
                bool landsHeads = (static_cast<int>(halfTurns) % 2) == 0;
                if (landsHeads != heads) halfTurns += 1.0f;
                landFrom_ = angle_;
                landTo_ = halfTurns * 3.1415927f;
                landS_ = 0.0f;
                state_ = State::Landing;
            }
            break;
        case State::Landing: {
            landS_ += dt;
            float u = clamp01(landS_ / kLandS);
            float ease = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
            angle_ = landFrom_ + (landTo_ - landFrom_) * ease;
            if (u >= 1.0f) {
                angle_ = fmodf(landTo_, kTwoPi);
                state_ = State::Resting;
                glintS_ = kGlintEveryS - 0.6f; // a glint right after landing
            }
            break;
        }
    }

    float c = cosf(angle_);
    float width = fabsf(c);             // how much of the face we see
    bool heads = c >= 0.0f;
    Color base = heads ? kGold : kSilver;
    const char *const *emblem = heads ? kHeads : kTails;

    FaceFrame frame{};
    for (int ly = 0; ly < FACE_HEIGHT; ly++) {
        for (int lx = 0; lx < FACE_WIDTH; lx++) {
            // 3x3 supersampled coverage of the (horizontally squashed) disc.
            int hits = 0;
            for (int sy = 0; sy < 3; sy++) {
                for (int sx = 0; sx < 3; sx++) {
                    float u = lx + (sx + 0.5f) / 3.0f - 4.0f;
                    float v = ly + (sy + 0.5f) / 3.0f - 4.0f;
                    float w = fmaxf(width, 0.12f);
                    if ((u / w) * (u / w) + v * v <= kR * kR) hits++;
                }
            }
            if (!hits) continue;
            float cover = hits / 9.0f;
            Color px;
            if (width < 0.3f) {
                px = kRim;                      // edge-on: just the rim
            } else {
                px = base;
                // The emblem only once the face is turned towards us.
                if (width > 0.75f) {
                    // Sample the emblem un-squashed, centred.
                    int ex = static_cast<int>(lroundf(3.5f + (lx - 3.5f) / width));
                    if (ex >= 0 && ex < FACE_WIDTH) {
                        char e = emblem[ly][ex];
                        if (e == 'B') px = kGoldBright;
                        else if (e == 'D') px = Color{0.0f, 0.0f, 0.0f};
                    }
                }
                px = scale(px, 0.55f + 0.45f * width); // darker as it turns away
            }
            if (state_ == State::Resting && glintS_ < 0.6f) {
                // A diagonal glint sweeping across the coin.
                float band = (lx + ly) - glintS_ / 0.6f * 16.0f + 1.0f;
                if (fabsf(band) < 1.0f) px = lerp(px, Color{10.0f, 10.0f, 8.0f}, 0.6f * (1.0f - fabsf(band)));
            }
            orient_.put(frame, lx, ly, scale(px, cover));
        }
    }
    clampFrame(frame);
    return frame;
}
