/*****************************************************************************
* | File      	:   MoodRingFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Mood ring colored by the RP2350's internal temperature
*                   sensor.
******************************************************************************/
#include "MoodRingFace.h"

#include "DieTemperature.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    // Датчик вимірює температуру самого чипа: вона зазвичай на кілька градусів
    // вища за повітря (чип і світлодіоди трохи гріються). Струсніть брелок —
    // на 3 секунди з'явиться число градусів; якщо воно завищене, задайте тут
    // поправку (наприклад -3.0f).
    constexpr float kTempOffsetC = 0.0f;
    constexpr float kSmoothingS  = 4.0f;   // згладжування: колір змінюється плавно, а не стрибками
    constexpr float kShowDigitsS = 3.0f;   // скільки показувати число після струшування (с)
    constexpr float kBreathS     = 4.0f;   // період «дихання» кільця (с)

    // Колір залежно від температури (°C), між точками — плавний перехід.
    constexpr GradientStop kMood[] = {
        {8.0f,  Color{2.4f, 6.0f, 10.0f}},  // крижаний блакитний (холодно)
        {16.0f, Color{0.0f, 7.5f, 9.0f}},   // бірюзовий
        {22.0f, Color{0.0f, 8.5f, 3.4f}},   // смарагдовий (кімнатна)
        {27.0f, Color{10.0f, 5.5f, 0.0f}},  // бурштиновий (тепло, в долоні)
        {32.0f, Color{10.0f, 3.0f, 2.4f}},  // кораловий (гаряче)
    };

    // 3x5 digits for the temperature readout.
    constexpr const char *kDigits[10][5] = {
        {"###", "#.#", "#.#", "#.#", "###"}, {".#.", "##.", ".#.", ".#.", "###"},
        {"###", "..#", "###", "#..", "###"}, {"###", "..#", ".##", "..#", "###"},
        {"#.#", "#.#", "###", "..#", "..#"}, {"###", "#..", "###", "..#", "###"},
        {"###", "#..", "###", "#.#", "###"}, {"###", "..#", ".#.", ".#.", ".#."},
        {"###", "#.#", "###", "#.#", "###"}, {"###", "#.#", "###", "..#", "###"},
    };
}

MoodRingFace::MoodRingFace() {
    die_temp_begin();
}

MoodRingFace::~MoodRingFace() {
    die_temp_end(); // the sensor and ADC clock cost power; off when not shown
}

void MoodRingFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    orient_.update(sample);
}

FaceFrame MoodRingFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    t_ += dt;
    motion_.update(sample_, dt);

    // Read about 20 times a second; heavy smoothing hides the sensor noise.
    sampleTimerS_ += dt;
    if (sampleTimerS_ >= 0.05f) {
        float c = die_temp_read_c() + kTempOffsetC;
        if (!haveTemp_) {
            tempC_ = c;
            haveTemp_ = true;
        } else {
            tempC_ += (c - tempC_) * clamp01(sampleTimerS_ / kSmoothingS);
        }
        sampleTimerS_ = 0.0f;
    }

    if (motion_.shaking() && motion_.shookLongEnough()) showDigitsS_ = kShowDigitsS;
    showDigitsS_ -= dt;

    Color mood = gradient(kMood, tempC_);
    FaceFrame frame{};

    if (showDigitsS_ > 0.0f) {
        int v = static_cast<int>(lroundf(clampf(tempC_, 0.0f, 99.0f)));
        int d[2] = {v / 10, v % 10};
        for (int n = 0; n < 2; n++) {
            for (int r = 0; r < 5; r++) {
                for (int c = 0; c < 3; c++) {
                    if (kDigits[d[n]][r][c] == '#') orient_.put(frame, n * 4 + c, 1 + r, mood);
                }
            }
        }
        // Degree mark.
        orient_.put(frame, 7, 0, scale(mood, 0.8f));
    } else {
        float breath = 0.72f + 0.28f * sinf(t_ * 6.2832f / kBreathS);
        float glowAng = t_ * 0.9f;
        for (int ly = 0; ly < FACE_HEIGHT; ly++) {
            for (int lx = 0; lx < FACE_WIDTH; lx++) {
                float u = lx - 3.5f, v = ly - 3.5f;
                float r = sqrtf(u * u + v * v);
                float ring = expf(-(r - 2.9f) * (r - 2.9f) / 0.55f);
                // A brighter spot slowly travelling round the ring.
                float a = atan2f(v, u) - glowAng;
                a = a - 6.2832f * floorf((a + 3.1416f) / 6.2832f);
                float glint = 1.0f + 0.5f * expf(-a * a / 0.5f);
                orient_.put(frame, lx, ly, scale(mood, ring * breath * glint));
            }
        }
    }
    clampFrame(frame);
    return frame;
}
