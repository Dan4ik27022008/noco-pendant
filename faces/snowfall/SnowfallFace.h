/*****************************************************************************
* | File      	:   SnowfallFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Snowfall: flakes drift down along real gravity and pile
*                   up into drifts that slide when tilted. Shake it like a
*                   snow globe to stir the pile back up into the air.
******************************************************************************/
#ifndef SNOWFALLFACE_H
#define SNOWFALLFACE_H

#include "Face.h"
#include "FaceUtil.h"

class SnowfallFace : public Face {
public:
    SnowfallFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    struct Flake {
        float x, y, vx, vy, phase;
        bool alive;
    };
    static constexpr int kMaxFlakes = 48;

    Flake *spawn();
    void stirUp();

    fx::Rng rng_;
    fx::MotionMeter motion_;
    fx::SandGrid pile_;
    ImuSample sample_{};
    Flake flakes_[kMaxFlakes] = {};
    float gx_ = 0.0f, gy_ = -1.0f;   // gravity (screen), raw, shrinks when flat
    float spawnTimerS_ = 0.0f;
    float pileStepS_ = 0.0f;
    float meltTimerS_ = 0.0f;
    float stirCooldownS_ = 0.0f;
};

#endif // SNOWFALLFACE_H
