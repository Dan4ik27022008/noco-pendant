/*****************************************************************************
* | File      	:   AquariumFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Mini aquarium: an orange fish swims to and fro, wagging
*                   its tail, turquoise bubbles rise from the bottom and two
*                   strands of seaweed sway.
******************************************************************************/
#ifndef AQUARIUMFACE_H
#define AQUARIUMFACE_H

#include "Face.h"
#include "FaceUtil.h"

class AquariumFace : public Face {
public:
    AquariumFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    struct Bubble {
        float x, y, speed, phase;
        bool alive;
    };
    static constexpr int kMaxBubbles = 6;

    void updateFish(float dt);
    void updateBubbles(float dt);

    fx::Rng rng_;
    fx::Orientation orient_;
    float t_ = 0.0f;

    float fishX_ = 1.0f, fishY_ = 2.0f, fishTargetY_ = 2.0f;
    int fishDir_ = 1;          // +1 swims right, -1 left
    float pauseS_ = 0.0f;      // resting at a wall before turning
    float tailS_ = 0.0f;

    Bubble bubbles_[kMaxBubbles] = {};
    float bubbleTimerS_ = 0.5f;
};

#endif // AQUARIUMFACE_H
