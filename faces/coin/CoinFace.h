/*****************************************************************************
* | File      	:   CoinFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Coin toss: shaking spins the coin; once still it slows
*                   and lands on heads (gold, sun emblem) or tails (silver,
*                   "1").
******************************************************************************/
#ifndef COINFACE_H
#define COINFACE_H

#include "Face.h"
#include "FaceUtil.h"

class CoinFace : public Face {
public:
    CoinFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    enum class State { Resting, Spinning, Landing };

    fx::Rng rng_;
    fx::MotionMeter motion_;
    fx::Orientation orient_;
    ImuSample sample_{};
    State state_ = State::Resting;
    float angle_ = 0.0f;        // spin angle; cos > 0 shows heads
    float landFrom_ = 0.0f, landTo_ = 0.0f, landS_ = 0.0f;
    float glintS_ = 0.0f;
};

#endif // COINFACE_H
