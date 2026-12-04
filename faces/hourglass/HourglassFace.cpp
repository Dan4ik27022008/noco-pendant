/*****************************************************************************
* | File      	:   HourglassFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Hourglass with falling sand that flows with gravity.
******************************************************************************/
#include "HourglassFace.h"

#include "pico/time.h"

#include <array>

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kGrainIntervalS = 0.9f;  // як часто одна піщинка проходить горлечко (с)
    constexpr float kStepS          = 0.07f; // швидкість падіння піщинок (с на клітинку)
    constexpr float kColorBlendS    = 2.0f;  // за скільки секунд пісок плавно змінює колір
    constexpr bool  kShowGlass      = true;  // тьмяний контур скла навколо колб

    // Кольори піску: кожен переворот — наступний колір.
    constexpr std::array kSandColors = {
        Color{10.0f, 6.5f, 1.2f},  // золотий пісок
        Color{10.0f, 3.4f, 2.4f},  // кораловий
        Color{0.0f, 7.2f, 10.0f},  // бірюзовий
        Color{10.5f, 3.4f, 6.0f},  // рожевий
        Color{4.5f, 9.0f, 0.0f},   // лаймовий
        Color{7.2f, 0.0f, 10.0f},  // фіолетовий
    };
    constexpr Color kGlassColor{1.2f, 1.6f, 2.6f};

    // The glass, in screen rows (USB port at the top): two bulbs with a
    // two-cell neck in the middle. When the pendant hangs, the bulbs are
    // above and below each other.
    constexpr const char *kShape[FACE_HEIGHT] = {
        "########",
        ".######.",
        "..####..",
        "...##...",
        "...##...",
        "..####..",
        ".######.",
        "########",
    };

    // The sand: 12 grains. A pile of loose sand in a bulb is a 45-degree
    // cone, and with the neck two cells wide a cone of 12 (6 + 4 + 2) is
    // exactly what a bulb holds without the pile reaching the neck -- any
    // more and the last grains would jam there instead of running through.
    // It starts in the bulb that's on top while the pendant hangs (USB port
    // down puts screen row 7 at the top).
    constexpr const char *kStartCone[FACE_HEIGHT] = {
        "........",
        "........",
        "........",
        "........",
        "........",
        "...oo...",
        "..oooo..",
        ".oooooo.",
    };
}

bool HourglassFace::insideGlass(int x, int y) {
    return x >= 0 && x < FACE_WIDTH && y >= 0 && y < FACE_HEIGHT && kShape[y][x] == '#';
}

bool HourglassFace::inNeck(int x, int y) {
    return y == 3 || y == 4;
}

HourglassFace::HourglassFace() : rng_(static_cast<uint32_t>(time_us_64()) | 1u) {
    sandColor_ = kSandColors[0];
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            if (!insideGlass(x, y)) {
                sand_.setWall(x, y);
            } else if (kStartCone[y][x] == 'o') {
                sand_.set(x, y, static_cast<uint8_t>(rng_.below(3)));
            }
        }
    }
}

void HourglassFace::feedImu(const ImuSample &sample) {
    screenGravity(sample, gx_, gy_);
    rng_.mix(imuEntropy(sample));
}

FaceFrame HourglassFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    neckTimerS_ += dt;

    // Turning over: the flow along the glass's long axis reverses.
    if (fabsf(gy_) > 0.55f) {
        int sign = gy_ > 0.0f ? 1 : -1;
        if (flowSign_ != 0 && sign != flowSign_) {
            colorIndex_ = (colorIndex_ + 1) % static_cast<int>(kSandColors.size());
        }
        flowSign_ = sign;
    }
    float blend = clamp01(dt * 3.0f / kColorBlendS);
    sandColor_ = lerp(sandColor_, kSandColors[colorIndex_], blend);

    stepTimerS_ += dt;
    if (stepTimerS_ >= kStepS) {
        stepTimerS_ = 0.0f;
        bool letOneThrough = neckTimerS_ >= kGrainIntervalS;
        int passed = 0;
        sand_.step(gx_, gy_, rng_, [&](int fx_, int fy, int tx, int ty) {
            (void)tx;
            // Entering the neck from a bulb is rationed: one grain per
            // interval, which is what makes it trickle like a real one.
            if (!inNeck(fx_, fy) && inNeck(tx, ty)) {
                if (!letOneThrough || passed > 0) return false;
                passed++;
            }
            return true;
        });
        if (passed > 0) neckTimerS_ = 0.0f;
    }

    FaceFrame frame{};
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            if (sand_.has(x, y)) {
                // Slightly different shades per grain give the pile texture.
                static constexpr float kShade[3] = {1.0f, 0.85f, 0.7f};
                putScreen(frame, x, y, scale(sandColor_, kShade[sand_.tag(x, y) % 3]));
            } else if (kShowGlass && !insideGlass(x, y)) {
                putScreen(frame, x, y, kGlassColor);
            }
        }
    }
    clampFrame(frame);
    return frame;
}
