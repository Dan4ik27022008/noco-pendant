/*****************************************************************************
* | File      	:   WinterArtFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Winter pixel art: snowman, snowflake and gift box in turn.
******************************************************************************/
#include "WinterArtFace.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kHoldS = 5.0f;   // скільки показувати кожну картинку (с)
    constexpr float kFadeS = 0.7f;   // плавна поява / зникнення (с)

    constexpr Color kWhite{8.5f, 8.5f, 9.0f};
    constexpr Color kHat{8.5f, 0.0f, 0.0f};
    constexpr Color kCarrot{10.0f, 3.4f, 0.0f};
    constexpr Color kScarf{0.0f, 7.0f, 0.0f};
    constexpr Color kIce{3.4f, 7.5f, 10.0f};
    constexpr Color kBox{10.0f, 0.0f, 0.0f};
    constexpr Color kRibbon{10.0f, 7.2f, 0.0f};

    // Keys: W white, H hat, N carrot nose, G scarf, I ice, R box, Y ribbon,
    // K eyes / buttons (dark), '.' nothing.
    constexpr const char *kSnowman[FACE_HEIGHT] = {
        "..HHHH..",
        ".HHHHHH.",
        ".WKWWKW.",
        ".WWNNWW.",
        "..GGGG..",
        ".WWKKWW.",
        "WWWWWWWW",
        ".WWWWWW.",
    };
    constexpr const char *kSnowflake[FACE_HEIGHT] = {
        "I..I..I.",
        ".I.I.I..",
        "..III...",
        "IIIWIII.",
        "..III...",
        ".I.I.I..",
        "I..I..I.",
        "........",
    };
    constexpr const char *kGift[FACE_HEIGHT] = {
        ".YY..YY.",
        "...YY...",
        "RRRYYRRR",
        "RRRYYRRR",
        ".RRYYRR.",
        ".RRYYRR.",
        ".RRYYRR.",
        ".RRYYRR.",
    };
    constexpr const char *const *kPictures[3] = {kSnowman, kSnowflake, kGift};
    constexpr float kCycleS = kHoldS + kFadeS;
}

void WinterArtFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
}

FaceFrame WinterArtFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    t_ += dt;
    elapsedS_ += dt;
    while (elapsedS_ >= kCycleS) {
        elapsedS_ -= kCycleS;
        index_ = (index_ + 1) % 3;
    }
    float fade = elapsedS_ < kFadeS ? elapsedS_ / kFadeS
               : (elapsedS_ > kHoldS ? 1.0f - (elapsedS_ - kHoldS) / kFadeS : 1.0f);

    // Little animations: the snowman blinks, the snowflake sparkles along
    // its arms, the ribbon shimmers.
    bool blink = fmodf(t_, 3.7f) < 0.15f;
    const char *const *art = kPictures[index_];

    FaceFrame frame{};
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            Color c{0, 0, 0};
            switch (art[y][x]) {
                case 'W': c = kWhite; break;
                case 'H': c = kHat; break;
                case 'N': c = kCarrot; break;
                case 'G': c = kScarf; break;
                case 'K': if (blink && y == 2) c = kWhite; break; // eyelids
                case 'I': {
                    float r = sqrtf((x - 3.0f) * (x - 3.0f) + (y - 3.0f) * (y - 3.0f));
                    float sparkle = 0.65f + 0.35f * sinf(t_ * 3.0f - r * 1.6f);
                    c = scale(kIce, sparkle);
                    break;
                }
                case 'R': c = kBox; break;
                case 'Y': c = scale(kRibbon, 0.8f + 0.2f * sinf(t_ * 4.0f + (x + y) * 0.8f)); break;
                default: break;
            }
            if (index_ == 1 && art[y][x] == 'W') c = scale(kWhite, 0.8f + 0.2f * sinf(t_ * 3.0f));
            if (!isBlack(c)) orient_.put(frame, x, y, scale(c, fade));
        }
    }
    clampFrame(frame);
    return frame;
}
