/*****************************************************************************
* | File      	:   FireworksFace.cpp
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   New Year fireworks: rockets bursting into falling sparks.
******************************************************************************/
#include "FireworksFace.h"

#include "pico/time.h"

#include <array>

using namespace fx;

namespace {
    // =========================================================================
    // НАЛАШТУВАННЯ
    // =========================================================================
    constexpr float kLaunchMinS = 0.7f;  // пауза між запусками ракет, від...
    constexpr float kLaunchMaxS = 1.9f;  // ...до (с)
    constexpr float kGravity    = 5.0f;  // наскільки швидко іскри падають (пікселів/с²)
    constexpr float kTrailS     = 0.18f; // довжина світних слідів (с)
    constexpr int   kSparksMin  = 12;    // скільки іскор у вибуху, від...
    constexpr int   kSparksMax  = 18;    // ...до

    constexpr Color kRocketColor{10.0f, 7.5f, 3.4f};
    constexpr std::array kBurstColors = {
        Color{10.0f, 0.0f, 0.0f},   // червоний
        Color{10.0f, 7.2f, 0.0f},   // золотий
        Color{0.0f, 9.0f, 0.0f},    // зелений
        Color{0.0f, 7.2f, 10.0f},   // бірюзовий
        Color{7.2f, 0.0f, 10.0f},   // фіолетовий
        Color{10.5f, 3.4f, 4.8f},   // рожевий
        Color{8.5f, 8.5f, 8.5f},    // білий
    };
}

FireworksFace::FireworksFace() : rng_(static_cast<uint32_t>(time_us_64()) ^ 0xB00Bu) {}

void FireworksFace::feedImu(const ImuSample &sample) {
    orient_.update(sample);
    rng_.mix(imuEntropy(sample));
}

FireworksFace::Particle *FireworksFace::alloc() {
    for (Particle &p : parts_) {
        if (!p.alive) {
            p = Particle{};
            p.alive = true;
            return &p;
        }
    }
    return nullptr;
}

void FireworksFace::launch() {
    Particle *p = alloc();
    if (!p) return;
    p->rocket = true;
    p->x = rng_.range(1.5f, 5.5f);
    p->y = 7.6f;
    p->vx = rng_.range(-0.8f, 0.8f);
    p->vy = -rng_.range(7.0f, 8.6f);
    p->life = 3.0f;
    p->color = kRocketColor;
}

void FireworksFace::burst(const Particle &rocket) {
    int n = kSparksMin + rng_.below(kSparksMax - kSparksMin + 1);
    Color a = kBurstColors[rng_.below(static_cast<int>(kBurstColors.size()))];
    Color b = rng_.chance(0.4f) ? kBurstColors[rng_.below(static_cast<int>(kBurstColors.size()))] : a;
    float speed = rng_.range(3.2f, 4.6f);
    for (int i = 0; i < n; i++) {
        Particle *p = alloc();
        if (!p) return;
        float ang = 6.2831853f * (i + rng_.range(0.0f, 0.6f)) / n;
        float s = speed * rng_.range(0.75f, 1.05f);
        p->x = rocket.x;
        p->y = rocket.y;
        p->vx = rocket.vx * 0.3f + cosf(ang) * s;
        p->vy = rocket.vy * 0.3f + sinf(ang) * s;
        p->life = rng_.range(0.9f, 1.4f);
        p->color = (i & 1) ? a : b;
    }
}

FaceFrame FireworksFace::getFrame(uint32_t dtUs) {
    float dt = dtUs / 1000000.0f;

    // Gravity in the picture's own coordinates: tilting bends the arcs.
    float lgx, lgy;
    orient_.localGravity(lgx, lgy);
    float m = sqrtf(lgx * lgx + lgy * lgy);
    if (m < 0.3f) { lgx = 0.0f; lgy = 1.0f; } else { lgx /= m; lgy /= m; }

    launchTimerS_ -= dt;
    if (launchTimerS_ <= 0.0f) {
        launch();
        if (rng_.chance(0.2f)) launch(); // sometimes a pair
        launchTimerS_ = rng_.range(kLaunchMinS, kLaunchMaxS);
    }

    float fade = expf(-dt / kTrailS);
    for (int y = 0; y < FACE_HEIGHT; y++)
        for (int x = 0; x < FACE_WIDTH; x++) glow_[y][x] = scale(glow_[y][x], fade);

    for (Particle &p : parts_) {
        if (!p.alive) continue;
        p.age += dt;
        float g = p.rocket ? kGravity * 0.8f : kGravity * 0.6f;
        p.vx += lgx * g * dt;
        p.vy += lgy * g * dt;
        if (!p.rocket) {
            float drag = expf(-1.6f * dt);
            p.vx *= drag;
            p.vy *= drag;
        }
        p.x += p.vx * dt;
        p.y += p.vy * dt;

        if (p.rocket) {
            // Bursts near the top of its climb.
            float climb = -(p.vx * lgx + p.vy * lgy);
            if (climb < 1.8f || p.y < 1.2f || p.y > 9.0f) {
                burst(p);
                p.alive = false;
                continue;
            }
        } else if (p.age >= p.life) {
            p.alive = false;
            continue;
        }

        float k = 1.0f;
        if (!p.rocket) {
            float u = p.age / p.life;
            k = 1.2f * (1.0f - u * u);
            if (u > 0.6f && rng_.chance(0.35f)) k *= 0.2f; // crackle as it dies
        }
        int x = static_cast<int>(lroundf(p.x)), y = static_cast<int>(lroundf(p.y));
        if (x >= 0 && x < FACE_WIDTH && y >= 0 && y < FACE_HEIGHT) {
            glow_[y][x] = maxc(glow_[y][x], scale(p.color, k));
        }
    }

    FaceFrame frame{};
    for (int y = 0; y < FACE_HEIGHT; y++)
        for (int x = 0; x < FACE_WIDTH; x++) orient_.put(frame, x, y, glow_[y][x]);
    clampFrame(frame);
    return frame;
}
