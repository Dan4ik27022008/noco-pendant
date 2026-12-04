/*****************************************************************************
* | File      	:   ChristmasTreeFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Christmas tree with a shimmering star, a garland of
*                   lights twinkling in changing colours and a few snowflakes
*                   drifting past.
******************************************************************************/
#ifndef CHRISTMASTREEFACE_H
#define CHRISTMASTREEFACE_H

#include "Face.h"
#include "FaceUtil.h"

class ChristmasTreeFace : public Face {
public:
    ChristmasTreeFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    static constexpr int kMaxLights = 12;
    static constexpr int kMaxSnow = 3;

    struct Light {
        int x, y;
        int color;
        float level, target, timerS;
    };
    struct Snow {
        float x, y;
        bool alive;
    };

    fx::Rng rng_;
    fx::Orientation orient_;
    Light lights_[kMaxLights];
    int lightCount_ = 0;
    Snow snow_[kMaxSnow] = {};
    float snowTimerS_ = 1.0f;
    float t_ = 0.0f;
};

#endif // CHRISTMASTREEFACE_H
