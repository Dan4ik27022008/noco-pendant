/*****************************************************************************
* | File      	:   main.cpp
* | Author      :   poconoco, https://www.youtube.com/@nocomake
* | Assisted by :   Claude AI code generation
* | Modified by :   Warden_XD, https://github.com/Dan4ik27022008
* | License     :   MIT
* | Function    :   Main execution routines for pendant with IMU, 8x8 RGB LED
*                   matrix and switchable faces.
******************************************************************************/

extern "C" {
    #include "DEV_Config.h"
    #include "WS2812.h"
    #include "QMI8658.h"
}

#include "pico/stdlib.h"
#include "pico/time.h"

#include "Face.h"
#include "FaceSwitcher.h"
#include "CrabFace.h"
#include "FluidFace.h"
#include "MinecraftFace.h"
#include "FlappyFace.h"
#include "SnakeFace.h"
#include "HeartFace.h"
#include "CatFace.h"
#include "LifeFace.h"

#include <array>
#include <cmath>

/*
- RGB LED matrix coordinates description
- =======================================
- The program is set so that when the USB port is facing upward,
- the upper left corner of the matrix is (0,0) and the lower right corner is (7,7)
 *
- Faces
- =====
- Each visualization is a Face (see faces/base/Face.h); FaceSwitcher shows
- one at a time out of the kFaceFactories list below, advancing to the next
- on a double-tap of the board's face. The list holds factories rather than
- Faces, so only the Face currently on screen exists (see FaceFactory in
- faces/base/Face.h).
 */

// Frame pacing: keep the physics/I2C loop well below the sensor+solver's
// natural speed so tilts feel smooth without hammering the I2C bus. Each
// Face here is cheap (small grid, ~70 particles), so this is the main lever
// for how fluid the animation looks; lower it further if there's headroom.
#define LOOP_DELAY_MS 0.025

// The time delta handed to Faces each frame is clamped to this range so a
// slow frame (e.g. while debugging) can't destabilize a solver or make
// FaceSwitcher's double-tap detection see an unreasonable jump, and so the
// first frame's delta isn't zero.
#define MIN_DT_S 0.0005f
#define MAX_DT_S 0.05f

// Overall display brightness, independent of whichever Face is active:
// 0.0 = off, 1.0 = the Face's own full-intensity output (see Color's
// scale in Face.h). Applied via per-pixel-per-channel dithering rather than
// directly scaling values down or blanking whole frames -- scaling shrinks
// the already-small 0..LED_BRIGHTNESS integer range further, leaving too
// few distinct levels for a smooth gradient or correct color-weight ratios;
// blanking whole frames dims correctly but flickers, since the entire
// display swings between lit and dark in lockstep. Dithering each channel
// independently spreads that same on/off averaging across many independent
// accumulators instead of one global one, so it settles on the right
// average brightness and hue without the whole matrix visibly strobing.
static constexpr float kBrightness = 0.3f;

// Налаштування автовимкнення за часом (вимкнення LED і WFI-сон після заданого часу)
static constexpr bool  kEnableAutoPowerOff      = true;    // true — увімкнути автовимкнення, false — вимкнути
static constexpr float kAutoPowerOffMinutes     = 60.0f;  // час до вимкнення у хвилинах (60.0f = 1 годинa)
static constexpr bool  kAutoPowerOffResetOnMove = true;    // false — загальний час роботи; true — скидати таймер при русі

// Налаштування енергозбереження (вимкнення LED і WFI-сон при перевертанні вниз)
static constexpr float kFaceDownZSign         = 1.0f;      // знак осі Z світлодіодами вниз (-1.0f або +1.0f)
static constexpr float kFaceDownZThreshold    = 0.85f;     // наскільки рівно лежить матрицею вниз
static constexpr float kFaceDownSleepDelaySec = 4.0f;      // затримка без рухів до вимкнення (секунд)
static constexpr uint32_t kDeepSleepPollMs    = 80;        // інтервал апаратного WFI-сну CPU (мс)

// Чутливість пробудження через сильну тряску
static constexpr float kWakeShakeThreshold    = 9.0f;      // поріг сили поштовху (менше = легше розбудити)
static constexpr int   kWakeRequiredShakes    = 2;         // скільки різких поштовхів потрібно
static constexpr uint64_t kWakeShakeWindowUs  = 500000;    // вікно часу для серії поштовхів (0.5 с)

// Per-pixel-per-channel dither accumulators for kBrightness; persists
// across frames regardless of which Face is currently active.
static std::array<std::array<std::array<float, 3>, FACE_HEIGHT>, FACE_WIDTH> ditherAcc;

static inline float clampf(float x, float lo, float hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

// Every Face in the double-tap cycle, in the order it's cycled through; the
// first entry is what shows at startup. Each line creates a Face rather than
// being one -- FaceSwitcher calls a factory only while its Face is on screen
// and deletes the Face again on the way out -- so a line can be commented
// out, reordered, or added here freely, and an entry that's never reached
// costs no RAM and no startup time.
static constexpr FaceFactory kFaceFactories[] = {
    [] () -> Face * { return new CrabFace{}; },

    [] () -> Face * { return new FluidFace{Color{0.0f, 1.0f, 0.0f}}; },  // green
    // [] () -> Face * { return new FluidFace{Color{0.6f, 0.2f, 0.0f}}; },  // yellow
    // [] () -> Face * { return new FluidFace{Color{0.0f, 0.4f, 0.4f}}; },  // cyan
    // [] () -> Face * { return new FluidFace{Color{1.0f, 0.0f, 0.0f}}; },  // red
    // [] () -> Face * { return new FluidFace{Color{0.4f, 0.0f, 0.4f}}; },  // magenta
    // [] () -> Face * { return new FluidFace{Color{0.3f, 0.3f, 0.2f}}; },  // white

    [] () -> Face * { return new LifeFace{}; },
    // [] () -> Face * { return new CatFace{}; },

    // [] () -> Face * { return new MinecraftFace{}; },
    // [] () -> Face * { return new FlappyFace{}; },
    [] () -> Face * { return new SnakeFace{}; },
    [] () -> Face * { return new HeartFace{}; },
};

int main()
{
    if (DEV_Module_Init() != 0) {
        return -1;
    }

    QMI8658_init();
    WS2812_init();

    // Constructing this also creates the first Face in kFaceFactories, and
    // nothing else; the rest are created only as they're switched to.
    static FaceSwitcher switcher(kFaceFactories);

    uint64_t lastUs = time_us_64();
    uint64_t awakeStartUs = lastUs;
    constexpr uint64_t kAutoPowerOffUs = static_cast<uint64_t>(kAutoPowerOffMinutes * 60.0f * 1000000.0f);

    // Стан глибокого сну та контролю нерухомості при перевертанні вниз
    bool isPowerSaveSleep = false;
    float faceDownStillSec = 0.0f;
    bool hasPrevOrient = false;
    float prevOrient[3] = {0.0f, 0.0f, 0.0f};

    float sleepBaselineAccelMag = 1.0f;
    float prevSleepAcc[3] = {0.0f, 0.0f, 0.0f};
    int shakeHits = 0;
    uint64_t firstShakeUs = 0;

    while (1)
    {
        if (isPowerSaveSleep) {
            // Переводимо ядро RP2350 у WFI-сон на 80 мс для збереження заряду
            sleep_ms(kDeepSleepPollMs);

            float acc[3], gyro[3];
            unsigned int timCount;
            QMI8658_read_xyz(acc, gyro, &timCount);

            float accelMag = sqrtf(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
            if (sleepBaselineAccelMag > 0.0f) {
                float magDelta = fabsf(accelMag - sleepBaselineAccelMag) / sleepBaselineAccelMag;
                float dx = (acc[0] - prevSleepAcc[0]) / sleepBaselineAccelMag;
                float dy = (acc[1] - prevSleepAcc[1]) / sleepBaselineAccelMag;
                float dz = (acc[2] - prevSleepAcc[2]) / sleepBaselineAccelMag;
                float vecJerk = sqrtf(dx * dx + dy * dy + dz * dz);

                float shakeStrength = (magDelta > vecJerk * 0.7f) ? magDelta : (vecJerk * 0.7f);
                uint64_t nowUs = time_us_64();

                if (shakeStrength > kWakeShakeThreshold) {
                    if (shakeHits == 0 || (nowUs - firstShakeUs) > kWakeShakeWindowUs) {
                        shakeHits = 1;
                        firstShakeUs = nowUs;
                    } else {
                        shakeHits++;
                    }

                    if (shakeHits >= kWakeRequiredShakes) {
                        isPowerSaveSleep = false;
                        faceDownStillSec = 0.0f;
                        hasPrevOrient = false;
                        shakeHits = 0;
                        awakeStartUs = nowUs;
                        lastUs = nowUs;
                        continue;
                    }
                } else if (shakeHits > 0 && (nowUs - firstShakeUs) > kWakeShakeWindowUs) {
                    shakeHits = 0;
                }
            }

            prevSleepAcc[0] = acc[0];
            prevSleepAcc[1] = acc[1];
            prevSleepAcc[2] = acc[2];
            continue;
        }

        DEV_Delay_ms(LOOP_DELAY_MS);

        uint64_t nowUs = time_us_64();
        float dtSeconds = clampf((float)(nowUs - lastUs) / 1000000.0f, MIN_DT_S, MAX_DT_S);
        uint32_t dtUs = (uint32_t)(dtSeconds * 1000000.0f);
        lastUs = nowUs;

        float acc[3], gyro[3];
        unsigned int timCount;
        QMI8658_read_xyz(acc, gyro, &timCount);

        ImuSample sample;
        sample.accel[0] = acc[0];
        sample.accel[1] = acc[1];
        sample.accel[2] = acc[2];
        sample.gyro[0] = gyro[0];
        sample.gyro[1] = gyro[1];
        sample.gyro[2] = gyro[2];

        float accelMag = sqrtf(acc[0] * acc[0] + acc[1] * acc[1] + acc[2] * acc[2]);
        if (accelMag > 0.0f) {
            sample.orientation[0] = acc[0] / accelMag;
            sample.orientation[1] = acc[1] / accelMag;
            sample.orientation[2] = acc[2] / accelMag;
        } else {
            sample.orientation[0] = sample.orientation[1] = sample.orientation[2] = 0.0f;
        }

        // Перевірка положення "світлодіодами вниз" без рухів (5 секунд)
        float orientJerk = 0.0f;
        if (hasPrevOrient) {
            float dx = sample.orientation[0] - prevOrient[0];
            float dy = sample.orientation[1] - prevOrient[1];
            float dz = sample.orientation[2] - prevOrient[2];
            orientJerk = sqrtf(dx * dx + dy * dy + dz * dz);
        }
        prevOrient[0] = sample.orientation[0];
        prevOrient[1] = sample.orientation[1];
        prevOrient[2] = sample.orientation[2];
        hasPrevOrient = true;

        if constexpr (kAutoPowerOffResetOnMove) {
            if (orientJerk > 0.08f) {
                awakeStartUs = nowUs;
            }
        }

        bool autoOffExpired = kEnableAutoPowerOff && ((nowUs - awakeStartUs) >= kAutoPowerOffUs);
        bool isFaceDown = (sample.orientation[2] * kFaceDownZSign) > kFaceDownZThreshold;

        if (isFaceDown && orientJerk < 0.05f) {
            faceDownStillSec += dtSeconds;
        } else {
            faceDownStillSec = 0.0f;
        }

        if (autoOffExpired || faceDownStillSec >= kFaceDownSleepDelaySec) {
            WS2812_clear();
            WS2812_show();
            for (int x = 0; x < FACE_WIDTH; x++) {
                for (int y = 0; y < FACE_HEIGHT; y++) {
                    ditherAcc[x][y][0] = ditherAcc[x][y][1] = ditherAcc[x][y][2] = 0.0f;
                }
            }

            isPowerSaveSleep = true;
            faceDownStillSec = 0.0f;
            sleepBaselineAccelMag = (accelMag > 0.0f) ? accelMag : 1.0f;
            prevSleepAcc[0] = acc[0];
            prevSleepAcc[1] = acc[1];
            prevSleepAcc[2] = acc[2];
            shakeHits = 0;
            continue;
        }

        switcher.feedImu(sample);
        FaceFrame frame = switcher.getFrame(dtUs);

        WS2812_clear();
        for (int x = 0; x < FACE_WIDTH; x++)
        {
            for (int y = 0; y < FACE_HEIGHT; y++)
            {
                const Color &p = frame.pixels[x][y];
                float targets[3] = {p.r * kBrightness, p.g * kBrightness, p.b * kBrightness};

                // Each channel's true (fractional, brightness-scaled) target
                // is accumulated over time and only the integer part is
                // ever sent to the LED; the fractional remainder carries
                // into the next frame. So e.g. a target of 0.4 shows as 1
                // on ~40% of frames and 0 the rest, averaging out to the
                // right brightness and hue without ever needing to round a
                // small value down to a flat, wrong zero.
                uint8_t out[3];
                for (int c = 0; c < 3; c++) {
                    ditherAcc[x][y][c] += targets[c];
                    float level = floorf(ditherAcc[x][y][c]);
                    ditherAcc[x][y][c] -= level;
                    out[c] = (uint8_t)level;
                }
                WS2812_set_pixel(x, y, out[0], out[1], out[2]);
            }
        }
        WS2812_show();
    }

    DEV_Module_Exit();
}
