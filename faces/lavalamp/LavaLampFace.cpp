/*****************************************************************************
* | File      	:   LavaLampFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Lava lamp: metaball wax blobs rising and sinking along
*                   gravity.
******************************************************************************/
#include "LavaLampFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr int   kBaseBlobs  = 4;      // скільки крапель воску у спокої (3–4)
    constexpr float kRiseAccel  = 2.2f;   // сила спливання/занурення (пікселів/с²)
    constexpr float kDrag       = 1.3f;   // в'язкість: більше = повільніше
    constexpr float kHeatRate   = 0.22f;  // як швидко віск гріється внизу й холоне вгорі
    constexpr float kMergeAfterS = 4.0f;  // через скільки секунд після струшування краплі зливаються

    // Кольори воску: край краплі -> середина -> гаряче ядро.
    constexpr GradientStop kWax[] = {
        {0.0f, Color{9.0f, 0.4f, 0.0f}},   // червоний край
        {0.5f, Color{10.0f, 3.4f, 0.0f}},  // помаранчевий
        {1.0f, Color{10.0f, 6.0f, 0.4f}},  // жовто-помаранчеве ядро
    };
    // Тьмяна рідина навколо воску; Color{0,0,0} — вимкнути.
    constexpr Color kLiquid{2.0f, 0.0f, 3.4f};

    // Інші варіанти воску (замініть kWax):
    //   синій:   {0.0, {0,2.0,9}}, {0.5, {0,5,10}}, {1.0, {3.4,8,10}}
    //   зелений: {0.0, {0,6,0}},   {0.5, {3.4,9,0}}, {1.0, {7,10,2}}

    constexpr float kStartRadii[kBaseBlobs] = {1.35f, 1.15f, 1.0f, 0.9f};
    constexpr float kMinSplitR = 0.8f;
    constexpr float kC = 3.5f;
}

LavaLampFace::LavaLampFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0x1A7Au) {
    for (int i = 0; i < kBaseBlobs; i++) {
        blobs_[i] = Blob{
            rng_.range(1.5f, 5.5f), rng_.range(1.0f, 6.0f), 0.0f, 0.0f,
            kStartRadii[i], static_cast<float>(i) / kBaseBlobs,
        };
    }
    count_ = kBaseBlobs;
}

void LavaLampFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    float gx, gy;
    screenGravity(sample, gx, gy);
    float m = sqrtf(gx * gx + gy * gy);
    if (m > 0.3f) {
        // Lying flat keeps the last "down" rather than stalling the lamp.
        gx_ = gx / m;
        gy_ = gy / m;
    }
    rng_.mix(imuEntropy(sample));
}

void LavaLampFace::split() {
    int big = -1;
    for (int i = 0; i < count_; i++) {
        if (blobs_[i].r >= kMinSplitR && (big < 0 || blobs_[i].r > blobs_[big].r)) big = i;
    }
    if (big < 0 || count_ >= kMaxBlobs) return;

    Blob &a = blobs_[big];
    float r = a.r * 0.7071f; // two halves of the same area
    float ang = rng_.range(0.0f, 6.2832f);
    float dx = cosf(ang), dy = sinf(ang);
    Blob b = a;
    a.r = b.r = r;
    a.x += dx * 0.5f; a.y += dy * 0.5f;
    b.x -= dx * 0.5f; b.y -= dy * 0.5f;
    a.vx += dx * 1.6f; a.vy += dy * 1.6f;
    b.vx -= dx * 1.6f; b.vy -= dy * 1.6f;
    blobs_[count_++] = b;
}

void LavaLampFace::mergeClose(float dt) {
    if (count_ <= kBaseBlobs || sinceSplitS_ < kMergeAfterS) return;
    // Broken-off pieces drift towards their nearest neighbour so they meet
    // up again instead of circulating separately forever.
    for (int i = 0; i < count_; i++) {
        int near = -1;
        float best = 1e9f;
        for (int j = 0; j < count_; j++) {
            if (j == i) continue;
            float dx = blobs_[j].x - blobs_[i].x, dy = blobs_[j].y - blobs_[i].y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best) { best = d2; near = j; }
        }
        if (near >= 0 && best > 0.01f) {
            float d = sqrtf(best);
            blobs_[i].vx += (blobs_[near].x - blobs_[i].x) / d * 0.6f * dt;
            blobs_[i].vy += (blobs_[near].y - blobs_[i].y) / d * 0.6f * dt;
        }
    }
    for (int i = 0; i < count_; i++) {
        for (int j = i + 1; j < count_; j++) {
            Blob &a = blobs_[i], &b = blobs_[j];
            float dx = a.x - b.x, dy = a.y - b.y;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < 0.75f * (a.r + b.r) && rng_.chance(0.8f * dt)) {
                float wa = a.r * a.r, wb = b.r * b.r, w = wa + wb;
                a.x = (a.x * wa + b.x * wb) / w;
                a.y = (a.y * wa + b.y * wb) / w;
                a.vx = (a.vx * wa + b.vx * wb) / w;
                a.vy = (a.vy * wa + b.vy * wb) / w;
                a.heat = (a.heat * wa + b.heat * wb) / w;
                a.r = sqrtf(w);
                blobs_[j] = blobs_[--count_];
                return;
            }
        }
    }
}

FaceFrame LavaLampFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    motion_.update(sample_, dt);
    splitCooldownS_ -= dt;
    sinceSplitS_ += dt;

    if (motion_.shaking()) {
        if (motion_.shookLongEnough() && splitCooldownS_ <= 0.0f) {
            split();
            splitCooldownS_ = 0.35f;
            sinceSplitS_ = 0.0f;
        }
        // Sloshing: random kicks while shaken.
        for (int i = 0; i < count_; i++) {
            blobs_[i].vx += rng_.range(-6.0f, 6.0f) * dt;
            blobs_[i].vy += rng_.range(-6.0f, 6.0f) * dt;
        }
    }
    mergeClose(dt);

    for (int i = 0; i < count_; i++) {
        Blob &b = blobs_[i];
        // Depth along gravity: 0 at the top of the lamp, 1 at the bottom.
        float depth = clamp01(((b.x - kC) * gx_ + (b.y - kC) * gy_) / 7.0f + 0.5f);
        if (depth > 0.72f) b.heat += kHeatRate * dt;        // heated from below
        else if (depth < 0.28f) b.heat -= kHeatRate * dt;   // cools at the top
        b.heat = clamp01(b.heat);

        // Warm wax is lighter than the liquid: up when hot, down when cold.
        float buoy = (b.heat - 0.5f) * 2.0f * kRiseAccel;
        b.vx -= gx_ * buoy * dt;
        b.vy -= gy_ * buoy * dt;
        // A little sideways wander so the blobs don't move in lockstep.
        b.vx += rng_.range(-0.4f, 0.4f) * dt;
        b.vy += rng_.range(-0.4f, 0.4f) * dt;

        float damp = expf(-kDrag * dt);
        b.vx *= damp;
        b.vy *= damp;
        b.x += b.vx * dt;
        b.y += b.vy * dt;

        // Soft glass walls.
        float m = b.r * 0.4f;
        if (b.x < m) { b.x = m; b.vx = fabsf(b.vx) * 0.3f; }
        if (b.x > 7.0f - m) { b.x = 7.0f - m; b.vx = -fabsf(b.vx) * 0.3f; }
        if (b.y < m) { b.y = m; b.vy = fabsf(b.vy) * 0.3f; }
        if (b.y > 7.0f - m) { b.y = 7.0f - m; b.vy = -fabsf(b.vy) * 0.3f; }
    }

    FaceFrame frame{};
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            // Compact metaball kernel (1 - d^2/R^2)^2 with R = 1.6 r: unlike
            // r^2/d^2 it has no long tails, so blobs only fuse when they
            // actually touch. A lone blob's surface (d = r) sits at f = 0.37.
            float f = 0.0f;
            for (int i = 0; i < count_; i++) {
                float dx = x - blobs_[i].x, dy = y - blobs_[i].y;
                float R2 = blobs_[i].r * blobs_[i].r * 2.56f;
                float q = 1.0f - (dx * dx + dy * dy) / R2;
                if (q > 0.0f) f += q * q;
            }
            // Soft edge around the surface: main.cpp's dithering turns these
            // in-between levels into smooth edges.
            float cover = smoothstep(0.22f, 0.45f, f);
            Color wax = gradient(kWax, clamp01((f - 0.37f) / 0.9f));
            putScreen(frame, x, y, lerp(kLiquid, wax, cover));
        }
    }
    clampFrame(frame);
    return frame;
}
