/*****************************************************************************
* | File      	:   FireFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Cosy fireplace: classic heat-diffusion fire with a
*                   black -> dark red -> orange -> yellow palette, always
*                   burning upwards; tilting the pendant blows the flames to
*                   one side like wind.
******************************************************************************/
#ifndef FIREFACE_H
#define FIREFACE_H

#include "Face.h"
#include "FaceUtil.h"

class FireFace : public Face {
public:
    FireFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    static constexpr int kRows = FACE_HEIGHT + 1; // one hidden row of embers

    void step();

    fx::Rng rng_;
    fx::Orientation orient_;
    float heat_[kRows][FACE_WIDTH] = {};
    float shown_[FACE_HEIGHT][FACE_WIDTH] = {};
    float stepTimerS_ = 0.0f;
    float wind_ = 0.0f;
};

#endif // FIREFACE_H
