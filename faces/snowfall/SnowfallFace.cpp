/*****************************************************************************
* | File      	:   SnowfallFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Snow falling along gravity and piling up; shaking stirs
*                   it up.
******************************************************************************/
#include "SnowfallFace.h"

#include "pico/time.h"

using namespace fx;

namespace {
    // =========================================================================
    // SETTINGS
    // =========================================================================
    constexpr float kFlakesPerS = 2.2f;  // how many snowflakes appear per second
    constexpr float kFallSpeed  = 1.6f;  // falling speed (pixels/s)
    constexpr float kDrift      = 0.6f;  // how much the flakes sway sideways
    constexpr int   kMaxPile    = 16;    // beyond this much snow at the bottom (~2 rows) it slowly melts
    constexpr float kMeltEveryS = 0.35f; // how often one flake melts from the drift while it's too big (s)

    constexpr Color kFlake{8.5f, 8.5f, 10.0f};
    constexpr Color kPile{5.0f, 5.5f, 8.0f};    // the drift is slightly bluer and dimmer
}

SnowfallFace::SnowfallFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0x5A0Fu) {}

void SnowfallFace::feedImu(const ImuSample &sample) {
    sample_ = sample;
    screenGravity(sample, gx_, gy_);
    rng_.mix(imuEntropy(sample));
}

SnowfallFace::Flake *SnowfallFace::spawn() {
    for (Flake &f : flakes_) {
        if (!f.alive) {
            f = Flake{};
            f.alive = true;
            f.phase = rng_.range(0.0f, 6.28f);
            return &f;
        }
    }
    return nullptr;
}

void SnowfallFace::stirUp() {
    // Snow-globe: every flake of the pile flies back up.
    for (int y = 0; y < FACE_HEIGHT; y++) {
        for (int x = 0; x < FACE_WIDTH; x++) {
            if (!pile_.has(x, y)) continue;
            Flake *f = spawn();
            if (!f) return;
            pile_.clear(x, y);
            f->x = static_cast<float>(x);
            f->y = static_cast<float>(y);
            f->vx = rng_.range(-5.0f, 5.0f);
            f->vy = rng_.range(-5.0f, 5.0f);
        }
    }
}

FaceFrame SnowfallFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;
    motion_.update(sample_, dt);
    stirCooldownS_ -= dt;

    float gmag = sqrtf(gx_ * gx_ + gy_ * gy_);
    float ux = gmag > 0.05f ? gx_ / gmag : 0.0f, uy = gmag > 0.05f ? gy_ / gmag : 1.0f;

    if (motion_.shaking()) {
        if (stirCooldownS_ <= 0.0f) {
            stirUp();
            stirCooldownS_ = 0.3f;
        }
        for (Flake &f : flakes_) {
            if (!f.alive) continue;
            f.vx += rng_.range(-30.0f, 30.0f) * dt;
            f.vy += rng_.range(-30.0f, 30.0f) * dt;
        }
    }

    // New flakes come in along the "top" edge, wherever that is now.
    spawnTimerS_ -= dt;
    if (spawnTimerS_ <= 0.0f && gmag > 0.3f) {
        spawnTimerS_ = rng_.range(0.5f, 1.5f) / kFlakesPerS;
        if (Flake *f = spawn()) {
            float across = rng_.range(-3.8f, 3.8f);
            f->x = 3.5f - ux * 4.4f - uy * across;
            f->y = 3.5f - uy * 4.4f + ux * across;
            f->vx = ux * kFallSpeed;
            f->vy = uy * kFallSpeed;
        }
    }

    for (Flake &f : flakes_) {
        if (!f.alive) continue;
        f.phase += dt * 2.2f;
        // Relax towards gentle falling plus a sideways sway (perpendicular
        // to gravity). Lying flat, gravity fades and the snow just floats.
        float sway = kDrift * sinf(f.phase);
        float tvx = gx_ * kFallSpeed - uy * sway;
        float tvy = gy_ * kFallSpeed + ux * sway;
        float k = clamp01(dt * 2.5f);
        f.vx += (tvx - f.vx) * k;
        f.vy += (tvy - f.vy) * k;
        f.x += f.vx * dt;
        f.y += f.vy * dt;

        int cx = static_cast<int>(lroundf(f.x)), cy = static_cast<int>(lroundf(f.y));
        bool onScreen = cx >= 0 && cx < FACE_WIDTH && cy >= 0 && cy < FACE_HEIGHT;
        if (onScreen && gmag > 0.3f && !pile_.has(cx, cy)) {
            // Landed: the next cell along gravity is the floor or the pile.
            int nx = static_cast<int>(lroundf(f.x + ux * 0.75f)), ny = static_cast<int>(lroundf(f.y + uy * 0.75f));
            bool falling = f.vx * ux + f.vy * uy > 0.3f;
            if (falling && pile_.blocked(nx, ny)) {
                pile_.set(cx, cy, 0);
                f.alive = false;
                continue;
            }
        }
        // Gone off the far side (or never coming back).
        if (f.x < -3.0f || f.x > 10.0f || f.y < -3.0f || f.y > 10.0f) f.alive = false;
    }

    // The pile behaves like sand: slides when tilted.
    pileStepS_ += dt;
    if (pileStepS_ >= 0.12f) {
        pileStepS_ = 0.0f;
        pile_.step(gx_, gy_, rng_, [](int, int, int, int) { return true; });
    }
    // A drift that gets too deep slowly melts from the top.
    meltTimerS_ += dt;
    if (meltTimerS_ >= kMeltEveryS) {
        meltTimerS_ = 0.0f;
        if (pile_.count() > kMaxPile) {
            // Remove the grain highest up (against gravity).
            int best = -1;
            float bestKey = 1e9f;
            for (int y = 0; y < FACE_HEIGHT; y++)
                for (int x = 0; x < FACE_WIDTH; x++)
                    if (pile_.has(x, y)) {
                        float key = x * ux + y * uy + rng_.range(0.0f, 0.3f);
                        if (key < bestKey) { bestKey = key; best = y * FACE_WIDTH + x; }
                    }
            if (best >= 0) pile_.clear(best % FACE_WIDTH, best / FACE_WIDTH);
        }
    }

    FaceFrame frame{};
    for (int y = 0; y < FACE_HEIGHT; y++)
        for (int x = 0; x < FACE_WIDTH; x++)
            if (pile_.has(x, y)) putScreen(frame, x, y, kPile);
    for (const Flake &f : flakes_) {
        if (!f.alive) continue;
        int cx = static_cast<int>(lroundf(f.x)), cy = static_cast<int>(lroundf(f.y));
        putScreen(frame, cx, cy, kFlake);
    }
    clampFrame(frame);
    return frame;
}
