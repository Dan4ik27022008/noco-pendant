/*****************************************************************************
* | File      	:   DiceFace.h
* | Author      :   Warden_XD, https://github.com/Dan4ik27022008
* | Assisted by :   Claude AI code generation
* | License     :   MIT
* | Function    :   Six-sided die: shaking flickers through random faces;
*                   once the pendant is laid down still, the roll slows and
*                   lands on 1..6 pips.
******************************************************************************/
#ifndef DICEFACE_H
#define DICEFACE_H

#include "Face.h"
#include "FaceUtil.h"

class DiceFace : public Face {
public:
    DiceFace();

    void feedImu(const ImuSample &sample) override;
    FaceFrame getFrame(uint32_t dtUs) override;

private:
    enum class State { Resting, Rolling, Settling };

    void flip();

    fx::Rng rng_;
    fx::MotionMeter motion_;
    fx::Orientation orient_;
    ImuSample sample_{};
    State state_ = State::Resting;
    int value_ = 6;
    float flipTimerS_ = 0.0f;
    float flipIntervalS_ = 0.07f;
    float landFlashS_ = 0.0f;
};

#endif // DICEFACE_H
