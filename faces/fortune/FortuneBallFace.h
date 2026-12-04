/*****************************************************************************
* | File      	:   FortuneBallFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Fortune-telling ball: a faint violet-blue fog shimmers at
*                   rest; shake it and let it settle, and an answer slowly
*                   surfaces from the fog -- green tick (yes), red cross (no)
*                   or yellow question mark (try again).
******************************************************************************/
#ifndef FORTUNEBALLFACE_H
#define FORTUNEBALLFACE_H

#include "Face.h"
#include "FaceUtil.h"

class FortuneBallFace : public Face {
public:
    FortuneBallFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    enum class State { Fog, Shaking, Reveal, Show, FadeOut };

    fx::Rng rng_;
    fx::MotionMeter motion_;
    fx::Orientation orient_;
    ImuSample sample_{};
    State state_ = State::Fog;
    float stateS_ = 0.0f;
    float fogPhase_ = 0.0f;
    float fogEnergy_ = 0.0f;  // 0 calm .. 1 swirling
    int answer_ = 0;
};

#endif // FORTUNEBALLFACE_H
