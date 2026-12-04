/*****************************************************************************
* | File      	:   AuroraFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Northern lights / plasma from 2D simplex noise.
******************************************************************************/
#include "AuroraFace.h"

#include "pico/time.h"

#include <cstdint>

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kSpeed   = 1.0f;   // швидкість перетікання хвиль (більше = швидше)
    constexpr float kScale   = 0.10f;  // розмір хвиль (менше = ширші, плавніші хвилі)
    constexpr float kMinGlow = 0.35f;  // найтемніші місця (0 = чорні провали, 1 = без провалів)

    constexpr GradientStop kColors[] = {
        {0.00f, Color{0.0f, 9.0f, 2.4f}},   // смарагдовий
        {0.40f, Color{0.0f, 7.2f, 10.0f}},  // бірюзовий
        {0.75f, Color{6.5f, 0.0f, 10.0f}},  // фіолетовий
        {1.00f, Color{0.0f, 9.0f, 2.4f}},   // і знову смарагдовий
    };

    // 2D simplex noise (Gustavson's reference algorithm), result ~[-1, 1].
    const uint8_t kPerm[256] = {
        151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,140,36,103,30,69,142,8,99,37,240,21,10,23,
        190,6,148,247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,57,177,33,88,237,149,56,87,174,20,
        125,136,171,168,68,175,74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,60,211,133,230,220,
        105,92,41,55,46,245,40,244,102,143,54,65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,200,196,
        135,130,116,188,159,86,164,100,109,198,173,186,3,64,52,217,226,250,124,123,5,202,38,147,118,126,255,
        82,85,212,207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,119,248,152,2,44,154,163,70,221,
        153,101,155,167,43,172,9,129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,218,246,97,228,
        251,34,242,193,238,210,144,12,191,179,162,241,81,51,145,235,249,14,239,107,49,192,214,31,181,199,
        106,157,184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,222,114,67,29,24,72,243,141,128,
        195,78,66,215,61,156,180};
    const float kGrad[8][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    inline int perm(int i) { return kPerm[i & 255]; }

    float simplex(float xin, float yin) {
        const float F2 = 0.36602540f; // (sqrt(3)-1)/2
        const float G2 = 0.21132487f; // (3-sqrt(3))/6
        float s = (xin + yin) * F2;
        int i = static_cast<int>(floorf(xin + s));
        int j = static_cast<int>(floorf(yin + s));
        float t = (i + j) * G2;
        float x0 = xin - (i - t), y0 = yin - (j - t);
        int i1 = x0 > y0 ? 1 : 0, j1 = x0 > y0 ? 0 : 1;
        float x1 = x0 - i1 + G2, y1 = y0 - j1 + G2;
        float x2 = x0 - 1.0f + 2.0f * G2, y2 = y0 - 1.0f + 2.0f * G2;
        int g0 = perm(i + perm(j)) & 7;
        int g1 = perm(i + i1 + perm(j + j1)) & 7;
        int g2 = perm(i + 1 + perm(j + 1)) & 7;
        float n = 0.0f;
        float t0 = 0.5f - x0 * x0 - y0 * y0;
        if (t0 > 0) { t0 *= t0; n += t0 * t0 * (kGrad[g0][0] * x0 + kGrad[g0][1] * y0); }
        float t1 = 0.5f - x1 * x1 - y1 * y1;
        if (t1 > 0) { t1 *= t1; n += t1 * t1 * (kGrad[g1][0] * x1 + kGrad[g1][1] * y1); }
        float t2 = 0.5f - x2 * x2 - y2 * y2;
        if (t2 > 0) { t2 *= t2; n += t2 * t2 * (kGrad[g2][0] * x2 + kGrad[g2][1] * y2); }
        return 70.0f * n;
    }
}

AuroraFace::AuroraFace() {
    // Start somewhere different in the noise each time.
    t_ = static_cast<float>(time_us_64() % 100000u) * 0.01f;
}

void AuroraFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
}

FaceFrame AuroraFace::getFrame(uint32_t dtUs) {
    t_ += dtUs / 1000000.0f * kSpeed;
    float t = t_;

    FaceFrame frame{};
    for (int ly = 0; ly < FACE_HEIGHT; ly++) {
        for (int lx = 0; lx < FACE_WIDTH; lx++) {
            // Hue layer: tall curtains (stretched vertically) drifting sideways.
            float h = simplex(lx * kScale + t * 0.06f, ly * kScale * 0.5f - t * 0.03f);
            // Brightness layer: broader, slower, moving the other way.
            float b = simplex(lx * kScale * 1.4f - t * 0.05f + 17.0f, ly * kScale * 1.4f + t * 0.03f + 5.0f);
            float hue = clamp01(0.5f + 0.7f * h);
            float glow = kMinGlow + (1.0f - kMinGlow) * smoothstep(-0.5f, 0.7f, b);
            orient_.put(frame, lx, ly, scale(gradient(kColors, hue), glow));
        }
    }
    clampFrame(frame);
    return frame;
}
