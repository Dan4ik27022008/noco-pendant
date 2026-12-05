/*****************************************************************************
* | File      	:   SkullFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Pixel-art skull with glowing eyes and a chattering jaw.
******************************************************************************/
#include "SkullFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // SETTINGS
    // =========================================================================
    constexpr bool  kEyeGlow     = true;   // red glow in the eye sockets
    constexpr float kGlowPeriodS = 3.0f;   // period of the glow's "breathing" (s)
    constexpr bool  kJawChatter  = true;   // the jaw chatters now and then
    constexpr float kChatterEveryS = 7.0f; // on average every N seconds

    constexpr Color kBone{8.5f, 8.0f, 6.5f};
    constexpr Color kEye{10.0f, 0.0f, 0.0f};

    // Cranium; 'E' marks the eye sockets (dark unless glowing).
    constexpr const char *kSkull[6] = {
        ".######.",
        "########",
        "#EE##EE#",
        "#EE##EE#",
        "###..###",
        ".######.",
    };
    // Jaw: teeth and chin, drawn below the cranium (and one row lower
    // while chattering).
    constexpr const char *kJaw[2] = {
        ".#.##.#.",
        "..####..",
    };
}

SkullFace::SkullFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0x5C011u) {
    nextChatterS_ = rng_.range(2.0f, kChatterEveryS);
}

void SkullFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
}

FaceFrame SkullFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    t_ += dt;

    int jawDrop = 0;
    if (kJawChatter) {
        if (chatterS_ < 0.0f) {
            nextChatterS_ -= dt;
            if (nextChatterS_ <= 0.0f) chatterS_ = 0.0f;
        } else {
            chatterS_ += dt;
            // Three quick clacks.
            jawDrop = (static_cast<int>(chatterS_ / 0.12f) & 1) ? 1 : 0;
            if (chatterS_ >= 0.72f) {
                chatterS_ = -1.0f;
                nextChatterS_ = rng_.range(0.5f, 1.5f) * kChatterEveryS;
            }
        }
    }

    float glow = 0.0f;
    if (kEyeGlow) {
        float s = sinf(t_ * 6.2831853f / kGlowPeriodS);
        glow = s > 0.0f ? s : 0.0f;
        if (chatterS_ >= 0.0f) glow = 1.0f; // eyes flare while it chatters
    }

    FaceFrame frame{};
    for (int r = 0; r < 6; r++) {
        for (int c = 0; c < FACE_WIDTH; c++) {
            char p = kSkull[r][c];
            if (p == '#') orient_.put(frame, c, r, kBone);
            else if (p == 'E' && glow > 0.0f) orient_.put(frame, c, r, scale(kEye, glow));
        }
    }
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < FACE_WIDTH; c++) {
            if (kJaw[r][c] == '#') orient_.put(frame, c, 6 + r + jawDrop, kBone);
        }
    }
    clampFrame(frame);
    return frame;
}
