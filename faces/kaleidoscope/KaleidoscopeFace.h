/*****************************************************************************
* | File      	:   KaleidoscopeFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Endless kaleidoscope: a few coloured points wander a
*                   4x4 sector leaving soft trails, mirrored into all four
*                   quadrants. Shaking gives the tube a twist.
******************************************************************************/
#ifndef KALEIDOSCOPEFACE_H
#define KALEIDOSCOPEFACE_H

#include "Face.h"
#include "FaceUtil.h"

class KaleidoscopeFace : public Face {
public:
    KaleidoscopeFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    static constexpr int kPoints = 5;
    static constexpr int kQ = 4; // sector size

    struct Point {
        float fx, fy, px, py; // Lissajous frequencies and phases
        float hue, hueSpeed;
    };

    void scramble();

    fx::Rng rng_;
    fx::MotionMeter motion_;
    ImuSample sample_{};
    Point points_[kPoints];
    Color trail_[kQ][kQ] = {};
    float t_ = 0.0f;
    float twistCooldownS_ = 0.0f;
};

#endif // KALEIDOSCOPEFACE_H
