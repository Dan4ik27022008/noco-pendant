/*****************************************************************************
* | File      	:   FireworksFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   New Year fireworks: rockets climb against gravity and
*                   burst into coloured sparks that arc, fade and crackle,
*                   leaving short glowing trails.
******************************************************************************/
#ifndef FIREWORKSFACE_H
#define FIREWORKSFACE_H

#include "Face.h"
#include "FaceUtil.h"

class FireworksFace : public Face {
public:
    FireworksFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    struct Particle {
        float x, y, vx, vy, age, life;
        Color color;
        bool rocket, alive;
    };
    static constexpr int kMaxParticles = 64;

    Particle *alloc();
    void launch();
    void burst(const Particle &rocket);

    fx::Rng rng_;
    fx::Orientation orient_;
    Particle parts_[kMaxParticles] = {};
    Color glow_[FACE_HEIGHT][FACE_WIDTH] = {};  // local coords, with trails
    float launchTimerS_ = 0.3f;
};

#endif // FIREWORKSFACE_H
