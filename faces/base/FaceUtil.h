/*****************************************************************************
* | File      	:   FaceUtil.h
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Small shared helpers for Faces: colors, random numbers,
*                    screen/gravity orientation, shake detection and a
*                    falling-sand grid.
******************************************************************************/
#ifndef FACEUTIL_H
#define FACEUTIL_H

#include "Face.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace fx {

// ---------------------------------------------------------------------------
// Colors
// ---------------------------------------------------------------------------

// Channel scale used by every Face: 0..kFull, where kFull is LED_BRIGHTNESS
// (see WS2812.h and Color in Face.h). main.cpp then multiplies by
// kBrightness (0.3) and dithers, so 10 -> LED level 3, 3.4 -> level 1.
constexpr float kFull = 10.0f;

// Dimmest channel value worth sending. Anything below this is dithered on
// so rarely that it reads as flicker rather than as a dim glow, so faint
// tails are dropped instead (see dropFaint()).
constexpr float kMinLit = 1.2f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float clamp01(float x) { return clampf(x, 0.0f, 1.0f); }
inline float smoothstep(float e0, float e1, float x) {
    float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

inline Color scale(Color c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline Color add(Color a, Color b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline Color lerp(Color a, Color b, float t) {
    return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)};
}
inline Color maxc(Color a, Color b) {
    return {a.r > b.r ? a.r : b.r, a.g > b.g ? a.g : b.g, a.b > b.b ? a.b : b.b};
}
inline Color clampColor(Color c) {
    return {clampf(c.r, 0.0f, kFull), clampf(c.g, 0.0f, kFull), clampf(c.b, 0.0f, kFull)};
}
inline Color dropFaint(Color c) {
    return {c.r < kMinLit ? 0.0f : c.r, c.g < kMinLit ? 0.0f : c.g, c.b < kMinLit ? 0.0f : c.b};
}
inline bool isBlack(Color c) { return c.r <= 0.0f && c.g <= 0.0f && c.b <= 0.0f; }

// Hue 0..1 (wrapping), saturation and value 0..1, on the kFull scale.
inline Color hsv(float h, float s, float v) {
    h = h - floorf(h);
    float h6 = h * 6.0f;
    int i = static_cast<int>(h6);
    float f = h6 - static_cast<float>(i);
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));
    float r, g, b;
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return {r * kFull, g * kFull, b * kFull};
}

// Piecewise-linear gradient through (t, color) stops sorted by t.
struct GradientStop {
    float t;
    Color c;
};
template <std::size_t N>
Color gradient(const GradientStop (&stops)[N], float t) {
    if (t <= stops[0].t) return stops[0].c;
    for (std::size_t i = 1; i < N; i++) {
        if (t <= stops[i].t) {
            float u = (t - stops[i - 1].t) / (stops[i].t - stops[i - 1].t);
            return lerp(stops[i - 1].c, stops[i].c, u);
        }
    }
    return stops[N - 1].c;
}

// ---------------------------------------------------------------------------
// Random numbers (xorshift32: tiny, fast, plenty for visuals)
// ---------------------------------------------------------------------------
class Rng {
public:
    explicit Rng(uint32_t seed = 0x9E3779B9u) { reseed(seed); }
    void reseed(uint32_t seed) { s_ = seed ? seed : 0x6D2B79F5u; }
    // Stirs extra entropy in (e.g. accelerometer noise) without losing state.
    void mix(uint32_t v) { s_ ^= v * 0x9E3779B1u; if (!s_) s_ = 0x6D2B79F5u; next(); }
    uint32_t next() {
        uint32_t x = s_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return s_ = x;
    }
    float uniform() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); } // [0, 1)
    float range(float lo, float hi) { return lo + (hi - lo) * uniform(); }
    int below(int n) { return static_cast<int>((static_cast<uint64_t>(next()) * static_cast<uint32_t>(n)) >> 32); }
    bool chance(float p) { return uniform() < p; }

private:
    uint32_t s_;
};

// Entropy from an IMU sample: the low bits of the raw readings are noise.
inline uint32_t imuEntropy(const ImuSample &s) {
    uint32_t v = 0;
    for (int i = 0; i < 3; i++) {
        v = v * 31u + static_cast<uint32_t>(static_cast<int32_t>(s.accel[i] * 1000.0f));
    }
    return v;
}

// ---------------------------------------------------------------------------
// Screen and gravity
// ---------------------------------------------------------------------------
// Screen coordinates: sx = column (0 left .. 7 right), sy = row (0 top .. 7
// bottom) as seen with the USB port at the top; stored as pixels[sy][sx].
inline void putScreen(FaceFrame &f, int sx, int sy, Color c) {
    if (sx < 0 || sx >= FACE_WIDTH || sy < 0 || sy >= FACE_HEIGHT) return;
    f.pixels[sy][sx] = c;
}
inline void addScreen(FaceFrame &f, int sx, int sy, Color c) {
    if (sx < 0 || sx >= FACE_WIDTH || sy < 0 || sy >= FACE_HEIGHT) return;
    f.pixels[sy][sx] = add(f.pixels[sy][sx], c);
}
inline void clampFrame(FaceFrame &f) {
    for (int y = 0; y < FACE_HEIGHT; y++)
        for (int x = 0; x < FACE_WIDTH; x++) f.pixels[y][x] = dropFaint(clampColor(f.pixels[y][x]));
}

// Direction things fall, in screen coordinates (unit length when the board
// is upright, shrinking towards 0 as it's laid flat). Same convention as
// FluidFace/HeartFace/CrabFace.
inline void screenGravity(const ImuSample &s, float &gx, float &gy) {
    gx = s.orientation[1];
    gy = -s.orientation[0];
}

// Keeps a picture upright by picking whichever of the four 90-degree
// rotations puts its bottom nearest to "down" (with hysteresis, and keeping
// the last choice while the pendant lies flat). Local coordinates: lx right,
// ly down, 0..7, as the picture is drawn.
class Orientation {
public:
    // rotation: 0 = USB port up, 1 = USB port left, 2 = USB port down (the
    // usual way the pendant hangs), 3 = USB port right.
    void update(const ImuSample &s) {
        // Only trust readings near 1 g: while the pendant is being shaken
        // the accelerometer mostly measures the shaking, and the picture
        // shouldn't spin around with it. The rest is smoothed a little.
        float mag = sqrtf(s.accel[0] * s.accel[0] + s.accel[1] * s.accel[1] + s.accel[2] * s.accel[2]);
        if (mag < 750.0f || mag > 1250.0f) return;
        float gx, gy;
        screenGravity(s, gx, gy);
        if (!init_) {
            gx_ = gx;
            gy_ = gy;
            init_ = true;
        }
        gx_ += (gx - gx_) * 0.03f;
        gy_ += (gy - gy_) * 0.03f;
        float planar = sqrtf(gx_ * gx_ + gy_ * gy_);
        if (planar < kMinPlanar) return;
        float ax = fabsf(gx_), ay = fabsf(gy_);
        if (ay > ax + kHysteresis) {
            rot_ = gy_ > 0.0f ? 0 : 2;
        } else if (ax > ay + kHysteresis) {
            rot_ = gx_ > 0.0f ? 1 : 3;
        }
    }
    int rotation() const { return rot_; }
    void setRotation(int r) { rot_ = r & 3; }

    void toScreen(float lx, float ly, float &sx, float &sy) const {
        int rx, ry, dx, dy;
        axes(rx, ry, dx, dy);
        float u = lx - kC, v = ly - kC;
        sx = kC + rx * u + dx * v;
        sy = kC + ry * u + dy * v;
    }
    void toScreen(int lx, int ly, int &sx, int &sy) const {
        float fx, fy;
        toScreen(static_cast<float>(lx), static_cast<float>(ly), fx, fy);
        sx = static_cast<int>(lroundf(fx));
        sy = static_cast<int>(lroundf(fy));
    }
    void put(FaceFrame &f, int lx, int ly, Color c) const {
        if (lx < 0 || lx >= FACE_WIDTH || ly < 0 || ly >= FACE_HEIGHT) return;
        int sx, sy;
        toScreen(lx, ly, sx, sy);
        putScreen(f, sx, sy, c);
    }
    void add(FaceFrame &f, int lx, int ly, Color c) const {
        if (lx < 0 || lx >= FACE_WIDTH || ly < 0 || ly >= FACE_HEIGHT) return;
        int sx, sy;
        toScreen(lx, ly, sx, sy);
        addScreen(f, sx, sy, c);
    }
    // Gravity in local (picture) coordinates: mostly (0, +1) when upright;
    // the x part is the sideways tilt.
    void localGravity(float &lgx, float &lgy) const {
        int rx, ry, dx, dy;
        axes(rx, ry, dx, dy);
        lgx = gx_ * rx + gy_ * ry;
        lgy = gx_ * dx + gy_ * dy;
    }
    void screenGravityVec(float &gx, float &gy) const { gx = gx_; gy = gy_; }

private:
    static constexpr float kC = 3.5f;
    static constexpr float kMinPlanar = 0.38f;
    static constexpr float kHysteresis = 0.22f;

    // Screen-space unit vectors of the picture's "right" and "down".
    void axes(int &rx, int &ry, int &dx, int &dy) const {
        switch (rot_) {
            case 0: rx = 1;  ry = 0;  dx = 0;  dy = 1;  break;
            case 1: rx = 0;  ry = -1; dx = 1;  dy = 0;  break;
            case 2: rx = -1; ry = 0;  dx = 0;  dy = -1; break;
            default: rx = 0; ry = 1;  dx = -1; dy = 0;  break;
        }
    }

    int rot_ = 2;
    bool init_ = false;
    float gx_ = 0.0f, gy_ = -1.0f;
};

// Draws an 8x8 picture given as 8 strings of palette keys ('.' or any key
// the lookup returns black for = off), upright via `o`, scaled by `k`.
template <typename Lookup>
void drawArt(FaceFrame &f, const Orientation &o, const char *const rows[FACE_HEIGHT], Lookup lookup, float k = 1.0f) {
    for (int ly = 0; ly < FACE_HEIGHT; ly++) {
        for (int lx = 0; lx < FACE_WIDTH && rows[ly][lx]; lx++) {
            Color c = lookup(rows[ly][lx]);
            if (!isBlack(c)) o.put(f, lx, ly, scale(c, k));
        }
    }
}

// ---------------------------------------------------------------------------
// Motion: shaking vs. lying still, from the accelerometer alone (so the
// gyro can stay powered down for these Faces).
// ---------------------------------------------------------------------------
class MotionMeter {
public:
    void update(const ImuSample &s, float dt) {
        if (!init_) {
            for (int i = 0; i < 3; i++) lp_[i] = s.accel[i];
            init_ = true;
        }
        float alpha = dt / (kTauS + dt);
        float d2 = 0.0f;
        for (int i = 0; i < 3; i++) {
            lp_[i] += alpha * (s.accel[i] - lp_[i]);
            float d = s.accel[i] - lp_[i];
            d2 += d * d;
        }
        jerk_ = sqrtf(d2);
        // Peak-hold with a fast exponential release: continuous shaking keeps
        // it topped up, while one tap (e.g. the double-tap that switches
        // Faces) dies away in well under kMinShakeS.
        level_ *= expf(-dt / kReleaseS);
        if (jerk_ > level_) level_ = jerk_;

        stillS_ = (jerk_ < kStillMg) ? stillS_ + dt : 0.0f;
        if (level_ > kShakeMg) {
            sinceShakeS_ = 0.0f;
            shakeS_ += dt;
        } else {
            sinceShakeS_ += dt;
            // Brief lulls between shakes don't end the shake.
            if (sinceShakeS_ > 0.4f) shakeS_ = 0.0f;
        }
    }
    bool shaking() const { return level_ > kShakeMg; }
    float level() const { return level_; }         // smoothed shake strength, mg
    float stillS() const { return stillS_; }       // seconds held steady
    float sinceShakeS() const { return sinceShakeS_; }
    float shakeS() const { return shakeS_; }       // length of the current shake
    // A deliberate shake: long enough that it isn't just a tap.
    bool shookLongEnough() const { return shakeS_ >= kMinShakeS; }

    static constexpr float kShakeMg = 550.0f;      // what counts as shaking
    static constexpr float kStillMg = 70.0f;       // what counts as steady
    static constexpr float kMinShakeS = 0.3f;      // shorter "shakes" are taps

private:
    static constexpr float kTauS = 0.15f;
    static constexpr float kReleaseS = 0.12f;

    bool init_ = false;
    float lp_[3] = {0, 0, 0};
    float jerk_ = 0.0f, level_ = 0.0f;
    float stillS_ = 0.0f, sinceShakeS_ = 100.0f, shakeS_ = 0.0f;
};

// ---------------------------------------------------------------------------
// Falling sand on the 8x8 screen grid: each step every grain tries to move
// one cell "down" along gravity, else slides diagonally. Used by the
// hourglass and the snow pile.
// ---------------------------------------------------------------------------
class SandGrid {
public:
    static constexpr int kCells = FACE_WIDTH * FACE_HEIGHT;
    static int idx(int x, int y) { return y * FACE_WIDTH + x; }

    bool has(int x, int y) const { return inside(x, y) && (occ_ & bit(x, y)); }
    bool blocked(int x, int y) const { return !inside(x, y) || (walls_ & bit(x, y)) || (occ_ & bit(x, y)); }
    uint8_t tag(int x, int y) const { return tag_[idx(x, y)]; }
    void set(int x, int y, uint8_t t) { occ_ |= bit(x, y); tag_[idx(x, y)] = t; }
    void clear(int x, int y) { occ_ &= ~bit(x, y); }
    void clearAll() { occ_ = 0; }
    void setWall(int x, int y) { walls_ |= bit(x, y); }
    bool isWall(int x, int y) const { return (walls_ & bit(x, y)) != 0; }
    int count() const { return __builtin_popcountll(occ_); }

    // One step. allow(fromX, fromY, toX, toY) may veto a move (e.g. the
    // hourglass neck letting one grain through at a time). Returns the
    // number of grains that moved.
    template <typename Allow>
    int step(float gx, float gy, Rng &rng, Allow allow) {
        float mag = sqrtf(gx * gx + gy * gy);
        if (mag < 0.3f) return 0;
        static const int kDx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
        static const int kDy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        float ang = atan2f(gy, gx);
        int k = static_cast<int>(lroundf(ang / 0.785398f)) & 7;

        // Bottom-most grains first, so a column falls together.
        uint8_t order[kCells];
        float key[kCells];
        int n = 0;
        for (int y = 0; y < FACE_HEIGHT; y++) {
            for (int x = 0; x < FACE_WIDTH; x++) {
                if (!(occ_ & bit(x, y))) continue;
                float kk = x * gx + y * gy;
                int j = n++;
                while (j > 0 && key[j - 1] < kk) {
                    key[j] = key[j - 1];
                    order[j] = order[j - 1];
                    j--;
                }
                key[j] = kk;
                order[j] = static_cast<uint8_t>(idx(x, y));
            }
        }

        int moved = 0;
        for (int i = 0; i < n; i++) {
            int x = order[i] % FACE_WIDTH, y = order[i] / FACE_WIDTH;
            int first = rng.chance(0.5f) ? 1 : 7;
            int dirs[3] = {k, (k + first) & 7, (k + 8 - first) & 7};
            for (int d : dirs) {
                int nx = x + kDx[d], ny = y + kDy[d];
                if (blocked(nx, ny)) continue;
                // No squeezing diagonally between two blocked cells.
                if (kDx[d] && kDy[d] && blocked(x + kDx[d], y) && blocked(x, y + kDy[d])) continue;
                if (!allow(x, y, nx, ny)) continue;
                uint8_t t = tag_[idx(x, y)];
                clear(x, y);
                set(nx, ny, t);
                moved++;
                break;
            }
        }
        return moved;
    }

private:
    static bool inside(int x, int y) { return x >= 0 && x < FACE_WIDTH && y >= 0 && y < FACE_HEIGHT; }
    static uint64_t bit(int x, int y) { return 1ull << idx(x, y); }
    uint64_t occ_ = 0, walls_ = 0;
    uint8_t tag_[kCells] = {};
};

} // namespace fx

#endif // FACEUTIL_H
