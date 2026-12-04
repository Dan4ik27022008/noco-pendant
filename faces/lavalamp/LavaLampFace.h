/*****************************************************************************
* | File      	:   LavaLampFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Lava lamp: soft metaball "wax" blobs that heat up at the
*                   bottom, rise, cool at the top and sink again -- always
*                   relative to real gravity. Shaking breaks big blobs into
*                   smaller ones, which slowly merge back.
******************************************************************************/
#ifndef LAVALAMPFACE_H
#define LAVALAMPFACE_H

#include "Face.h"
#include "FaceUtil.h"

class LavaLampFace : public Face {
public:
    LavaLampFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    struct Blob {
        float x, y, vx, vy, r, heat;
    };
    static constexpr int kMaxBlobs = 8;

    void split();
    void mergeClose(float dt);

    Blob blobs_[kMaxBlobs];
    int count_ = 0;
    fx::Rng rng_;
    fx::MotionMeter motion_;
    ImuSample sample_{};
    float gx_ = 0.0f, gy_ = -1.0f;  // last known "down" (unit, screen)
    float splitCooldownS_ = 0.0f;
    float sinceSplitS_ = 100.0f;
};

#endif // LAVALAMPFACE_H
